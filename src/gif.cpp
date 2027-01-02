#include "heif_parallel.hpp"
#include "gif.hpp"
#include "gif_palette.hpp"
#include "asset_pack.hpp"
#include <algorithm>
#include <cstring>
#include <stdexcept>
#include <string_view>
#include <utility>
namespace cpv {
namespace {
using pack::Bytes;using pack::View;
using Pixel=std::array<std::uint8_t,4>;
constexpr std::size_t retainedLimit=128u*1024u*1024u;
[[noreturn]] void bad(){throw std::runtime_error("invalid or unsupported GIF");}
struct Cursor{
    View b;std::size_t p{};
    unsigned byte(){if(p==b.size())bad();return b[p++];}
    unsigned word(){auto lo=byte();return lo|(byte()<<8);}
    View take(std::size_t n){if(n>b.size()-p)bad();auto v=b.subspan(p,n);p+=n;return v;}
    bool done()const{return p==b.size();}
};
Bytes subblocks(Cursor& c){
    Bytes out;
    // Validate full-length runs in place, then unpack with fixed-size
    // copies. Keep the checked cursor for short tails and mixed chains.
    const auto start=c.p;
    while(c.b.size()-c.p>=256&&c.b[c.p]==255)c.p+=256;
    const auto blocks=(c.p-start)/256;
    if(blocks>pack::limit/255)bad();
    if(blocks){
        // Reserve the checked short tail before copying. A final one-byte
        // block no longer doubles a multi-megabyte temporary allocation.
        const auto tail=c.p<c.b.size()?c.b[c.p]:0u;
        out.reserve(blocks*255+std::min<std::size_t>(tail,pack::limit-blocks*255));
        out.resize(blocks*255);
        for(std::size_t i=0;i<blocks;++i)
            std::memcpy(out.data()+255*i,c.b.data()+start+256*i+1,255);
    }
    for(;;){auto n=c.byte();if(!n)return out;auto v=c.take(n);
        if(n>pack::limit-out.size())bad();out.insert(out.end(),v.begin(),v.end());}
}
void skipblocks(Cursor& c){for(;;){auto n=c.byte();if(!n)return;(void)c.take(n);}}
std::vector<Pixel> table(Cursor& c,unsigned packed){
    std::vector<Pixel> p(2u<<(packed&7));
    for(auto& v:p){auto r=c.byte(),g=c.byte(),b=c.byte();v={static_cast<std::uint8_t>(b),static_cast<std::uint8_t>(g),static_cast<std::uint8_t>(r),255};}
    return p;
}
}
static Bytes lzw(View bytes,unsigned minimum,std::size_t expected,bool recover,Bytes out={}){
    if(minimum<2||minimum>11||!expected||expected>pack::limit/4||bytes.size()>pack::limit)bad();
    const unsigned clear=1u<<minimum,eoi=clear+1;
    // Each phrase is the preceding phrase followed by the first
    // literal of the next one, already contiguous in the output. Only
    // the pending dictionary entry can overlap the write position.
    unsigned next=eoi+1,width=minimum+1;
    struct Phrase {std::uint32_t offset,length;};
    std::array<Phrase,4096> phrases;
    Phrase previous{};
#if defined(__APPLE__) && defined(CPV_ARM64)
    const bool pairs=!decode_policy.scalar&&minimum<=8&&expected>=256;
#endif
    out.resize(expected);
    std::size_t written=0;
    // Nine to twelve bits always fit, even at bit seven. Read the
    // unaligned window directly and use a bounded tail at end of input.
    std::size_t cursor=0;
    auto remaining=[&]{return bytes.size()*8-cursor;};
    auto readCode=[&](unsigned n){
        const auto pos=cursor>>3;
        std::uint32_t word=0;
        if(bytes.size()-pos>=4)std::memcpy(&word,bytes.data()+pos,4);
        else{
            if(remaining()<n)bad();
            std::memcpy(&word,bytes.data()+pos,bytes.size()-pos);
        }
        const auto shift=cursor&7;
        cursor+=n;
        return (word>>shift)&((1u<<n)-1);
    };
    auto code=[&]{return readCode(width);};
    try{
    // Some encoders start with a literal. The initial dictionary is
    // already empty and the empty previous phrase rejects dictionary references.
    for(;;){
        // Some encoders emit EOI at the previous width if the very last
        // pixel grows the dictionary. Accept only an exact terminal code.
        if(written==expected&&width>minimum+1&&next==(1u<<(width-1))&&
           remaining()==width-1){
            if(readCode(width-1)==eoi)return out;
            bad();
        }
#if defined(__APPLE__) && defined(CPV_ARM64)
        // Two complete phrases from a stable dictionary. Read both
        // addresses before touching the output. Clear, EOI, the pending
        // entry and a code-width change always use the general decoder.
        if(pairs&&previous.length&&next+1<(1u<<width)&&expected-written>=32&&remaining()>=32){
            std::uint32_t word;
            std::memcpy(&word,bytes.data()+(cursor>>3),4);
            word>>=cursor&7;
            const auto mask=(1u<<width)-1;
            auto i=word&mask,j=(word>>width)&mask;
            if(std::max(i,j)<next&&(i^clear)>1&&(j^clear)>1){
                const auto a=i<clear?Phrase{0,1}:phrases[i];
                const auto b=j<clear?Phrase{0,1}:phrases[j];
                const auto length=std::max(a.length,b.length);
                if(length>32&&length<=64&&expected-written>=128){
                    // Both dictionary entries already point entirely
                    // inside the committed prefix. Load the longer
                    // phrases before either speculative tail is stored.
                    auto load=[&](unsigned code,Phrase p){
                        std::array<uint8x16_t,4> values;
                        for(unsigned k=0;k<4;++k)
                            values[k]=code<clear?vdupq_n_u8(std::uint8_t(code)):vld1q_u8(out.data()+p.offset+16*k);
                        return values;
                    };
                    auto x=load(i,a),y=load(j,b);
                    auto* dst=out.data()+written;
                    for(unsigned k=0;k<4;++k)vst1q_u8(dst+k*16,x[k]);
                    for(unsigned k=0;k<4;++k)vst1q_u8(dst+a.length+k*16,y[k]);
                    phrases[next++]={previous.offset,previous.length+1};
                    phrases[next++]={unsigned(written),a.length+1};
                    previous={unsigned(written)+a.length,b.length};
                    written+=a.length+b.length;
                    cursor+=2*width;
                    if(next==(1u<<width)&&width<12)++width;
                    continue;
                }
                if(length<=16||(length<=32&&expected-written>=64)){
                    // Longer phrases from flat areas can share the same
                    // bit window. Both source phrases are already complete.
                    const auto first=i<clear?vdupq_n_u8(std::uint8_t(i)):vld1q_u8(out.data()+a.offset);
                    const auto second=j<clear?vdupq_n_u8(std::uint8_t(j)):vld1q_u8(out.data()+b.offset);
                    auto* dst=out.data()+written;
                    if(a.length>16)vst1q_u8(dst+16,vld1q_u8(out.data()+a.offset+16));
                    vst1q_u8(dst,first);
                    vst1q_u8(dst+a.length,second);
                    if(b.length>16)vst1q_u8(dst+a.length+16,vld1q_u8(out.data()+b.offset+16));
                    phrases[next++]={previous.offset,previous.length+1};
                    phrases[next++]={unsigned(written),a.length+1};
                    previous={unsigned(written)+a.length,b.length};
                    written+=a.length+b.length;
                    cursor+=2*width;
                    if(next==(1u<<width)&&width<12)++width;
                    continue;
                }
            }
        }
#endif
        const unsigned in=code();
        if(in==clear){next=eoi+1;width=minimum+1;previous={};continue;}
        if(in==eoi){if(written!=expected)bad();return out;}
        if(in>next||in>=4096||written==expected)bad();
        const unsigned start=unsigned(written);
        if(in<clear){
            if(in>255)bad();
            out[written++]=std::uint8_t(in);
        }else{
            if(!previous.length)bad();
            const bool pending=in==next;
            const auto phrase=pending?previous:phrases[in];
            if(phrase.length+unsigned(pending)>expected-written)bad();
            // Short strings dominate many camera and web palettes. Read
            // first, then store, since the extra bytes can overlap. No
            // dictionary entry refers to the uncommitted suffix.
#ifdef CPV_ARM64
            // One load before one store also covers overlapping short
            // phrases. Both accesses must fit, including near the EOI.
            if(phrase.length<=16&&expected-written>=16){
                auto bytes16=vld1q_u8(out.data()+phrase.offset);
                vst1q_u8(out.data()+written,bytes16);
            }else
#else
            if(phrase.length<=8&&expected-written>=8){
                std::uint64_t word;
                std::memcpy(&word,out.data()+phrase.offset,8);
                std::memcpy(out.data()+written,&word,8);
            }else if(phrase.length<=16&&expected-written>=16){
                std::array<std::uint8_t,16> word;
                std::memcpy(word.data(),out.data()+phrase.offset,16);
                std::memcpy(out.data()+written,word.data(),16);
            }else
#endif
            if(phrase.length<=32&&expected-written>=32){
                std::array<std::uint8_t,32> word;
                std::memcpy(word.data(),out.data()+phrase.offset,32);
                std::memcpy(out.data()+written,word.data(),32);
            }else if(phrase.length>32&&phrase.length<=64){
                // Cover a medium phrase with two fixed loads. Both ranges
                // lie inside the completed phrase, even at the buffer end.
                const auto tail=phrase.length-32;
                auto* src=out.data()+phrase.offset;
                auto* dst=out.data()+written;
                std::memcpy(dst,src,32);
                std::memcpy(dst+tail,src+tail,32);
            }else if(phrase.length>64&&phrase.length<=128){
                const auto* src=out.data()+phrase.offset;
                auto* dst=out.data()+written;
                std::memcpy(dst,src,64);
                std::memcpy(dst+(phrase.length-64),src+(phrase.length-64),64);
            }else std::memcpy(out.data()+written,out.data()+phrase.offset,phrase.length);
            written+=phrase.length;
            if(pending)out[written++]=out[phrase.offset];
        }
        if(previous.length&&next<4096){
            phrases[next++]={previous.offset,previous.length+1};
            if(next==(1u<<width)&&width<12)++width;
        }
        previous={start,unsigned(written)-start};
    }
    }catch(const std::runtime_error&){
        if(!recover||!written)throw;
        out.resize(written);
        return out;
    }
}
Bytes decode_gif_lzw(View bytes,unsigned minimum,std::size_t expected){
    return lzw(bytes,minimum,expected,false);
}
struct GifStream {
    Bytes data;
    unsigned minimum,flags;
};
static void expand_gif(GifFrame& f,View compressed,unsigned min,unsigned flags,bool indexed,bool later,Bytes* workspace=nullptr){
    const auto w=f.image.width,h=f.image.height;
    const auto count=std::size_t(w)*h;
    // Reuse only temporary index rasters, never storage retained by a frame.
    // Every dictionary offset starts in the prefix written by this stream.
    auto indices=lzw(compressed,min,count,false,workspace?std::move(*workspace):Bytes{});
    auto colors=std::move(f.palette);
    if(f.transparent_index){
        // A transparent code needs no palette lookup. Some encoders reserve
        // a whole range above a short table in later delta frames.
        auto t=*f.transparent_index;
        if(t>=colors.size()){
            if(later)colors.resize(t+1);
        }else colors[t][3]=0;
    }
    const bool direct=indexed&&!(flags&64);
    if(indexed&&!direct)f.indices.resize(count);
    std::size_t i=0;
    auto row=[&](unsigned y){
        for(unsigned x=0;x<w;++x){
            auto index=indices[i++];
            if(index>=colors.size()){
                if(index!=f.transparent_index)bad();
                colors.resize(index+1);
            }
            const auto dest=std::size_t(y)*w+x;
            if(indexed)f.indices[dest]=index;
            else std::copy_n(colors[index].data(),4,f.image.pixels.data()+4*dest);
        }
    };
    bool checked=colors.size()==256;
#ifdef CPV_ARM64
    // A complete index bound also admits short local palettes to the
    // vector lookup. Fall back for reserved out-of-table transparency.
    if(!checked&&count>=256&&!decode_policy.scalar){
        auto peak=vdupq_n_u8(0);
        std::size_t k=0;
        for(;k+32<=count;k+=32){
            auto pair=vmaxq_u8(vld1q_u8(indices.data()+k),vld1q_u8(indices.data()+k+16));
            peak=vmaxq_u8(peak,pair);
        }
        auto high=vmaxvq_u8(peak);
        for(;k<count;++k)high=std::max(high,indices[k]);
        checked=high<colors.size();
    }
    if(!indexed&&!(flags&64)&&checked&&
       gif_detail::append_rows(indices,f.image.pixels,w,colors)){
        if(f.transparent_index&&*f.transparent_index>=colors.size())f.transparent_index.reset();
        if(workspace)*workspace=std::move(indices);
        return;
    }
#endif
    if(!indexed)f.image.pixels.resize(count*4);
    if(!(flags&64)&&!indexed&&checked){
        gif_detail::expand_rows(indices.data(),f.image.pixels.data(),count,w,colors);
        i=count;
    }else if(flags&64){
        constexpr unsigned start[]={0,4,2,1},step[]={8,8,4,2};
        for(unsigned pass=0;pass<4;++pass)for(unsigned y=start[pass];y<h;y+=step[pass]){
            if(!checked){row(y);continue;}
            auto offset=std::size_t(y)*w;
            if(indexed)std::memcpy(f.indices.data()+offset,indices.data()+i,w);
            else gif_detail::expand(indices.data()+i,f.image.pixels.data()+4*offset,w,colors);
            i+=w;
        }
    }else if(direct){
        // LZW already produced display-order indices. Verify any
        // unaddressable palette entries before transferring ownership.
        if(!checked)for(auto index:indices)if(index>=colors.size()){
            if(index!=f.transparent_index)bad();
            colors.resize(index+1);
        }
        i=indices.size();
        f.indices=std::move(indices);
    }else for(unsigned y=0;y<h;++y)row(y);
    if(i!=count)bad();
    if(f.transparent_index&&*f.transparent_index>=colors.size())f.transparent_index.reset();
    if(indexed)f.palette=std::move(colors);
    if(workspace)*workspace=std::move(indices);
}
GifFrame expand_gif_rectangle(const GifFrame& frame){
    if(!frame.stream)bad();
    GifFrame f=frame;
    const auto& source=*frame.stream;
    expand_gif(f,source.data,source.minimum,source.flags,true,true);
    f.stream.reset();
    return f;
}
static void parse_gif(View bytes,Gif& g,bool batch=true,bool viewer=false,bool indexedPoster=false,bool posterPrefix=false){
    // Parse in file order. Independent LZW streams can expand concurrently,
    // but palette changes, disposal and presentation remain ordered.
    struct Job { std::size_t index; Bytes data; unsigned minimum,flags; bool indexed; };
    std::vector<Job> jobs;
    std::size_t pendingBytes=0, pendingPixels=0;
    auto flush=[&](bool final=false){
        // A short, self-contained opaque loop fits in the same 24 MiB
        // working set as six 1 MP surfaces. Expand with the LZW workers
        // once, so the Apple presentation queue can hold immutable frames
        // without allocating another BGRA image on each transition.
        bool expandAll=false;
#if defined(__APPLE__) && defined(CPV_ARM64)
        expandAll=viewer&&final&&jobs.size()>=3&&jobs.size()<=12&&jobs.size()==g.frames.size()&&
            pendingPixels<=6u*1024*1024&&!decode_policy.scalar&&
            std::all_of(g.frames.begin(),g.frames.end(),[&](const GifFrame& f){
                return !f.x&&!f.y&&!f.transparent_index&&
                       f.image.width==g.width&&f.image.height==g.height;
            });
#else
        (void)final;
#endif
#ifdef CPV_ARM64
        const auto lanes=arm_decode_capacity();
#else
        const auto lanes=pendingPixels>=2u*1024*1024?6u:4u;
#endif
        // Per-batch ownership avoids thread-local retention after the file closes.
        // At most one temporary per lane, with at most 1 MiB kept between jobs.
        std::array<Bytes,6> scratch;
        heif_parallel_for<true>(0,jobs.size(),pendingPixels>=256*1024?lanes:1,
                               [&](std::size_t slot,unsigned worker){
            auto& job=jobs[slot];
            auto& f=g.frames[job.index];
            const bool indexed=job.indexed&&!expandAll;
            const bool reuse=!indexed&&jobs.size()>1&&!decode_policy.scalar&&
                std::size_t(f.image.width)*f.image.height<=(1u<<20);
            expand_gif(f,job.data,job.minimum,job.flags,indexed,job.index!=0,
                       reuse?&scratch[worker]:nullptr);
        });
        jobs.clear();pendingBytes=pendingPixels=0;
    };
    if(bytes.size()<13||bytes.size()>pack::limit)bad();
    Cursor c{bytes};auto sig=c.take(6);
    const std::string_view version(reinterpret_cast<const char*>(sig.data()),sig.size());
    if(version!="GIF87a"&&version!="GIF89a")bad();
    g.width=c.word();g.height=c.word();
    if(!g.width||!g.height||std::uint64_t(g.width)*g.height>pack::limit/4)bad();
    auto packed=c.byte(),bg=c.byte();(void)c.byte(); // pixel aspect ratio not applied
    std::vector<Pixel> global;
    if(packed&128){global=table(c,packed);if(bg>global.size())bad();
        // One-past-the-table is used as an unspecified background.
        if(bg<global.size())g.background=global[bg];}
    const auto header=bytes.first(c.p);
    GifFrame control;bool pending=false;
    std::size_t retained=0;
    while(!c.done()){
        auto tag=c.byte();
        // A repeated, identical logical screen between frames has no
        // effect. Never search inside compressed data for a new header.
        if(tag=='G'&&!pending&&!g.frames.empty()){
            auto rest=c.take(header.size()-1);
            if(!std::equal(rest.begin(),rest.end(),header.begin()+1))bad();
            continue;
        }
        if(tag==0x3b){
            // Orphan controls at the end have no image to affect.
            if(!c.done()||g.frames.empty())bad();
            flush(true);
            return;
        }
        if(tag==0x21){
            auto label=c.byte();
            if(label==0xf9){
                if(pending||c.byte()!=4)bad();
                auto flags=c.byte(),disposal=(flags>>2)&7;
                if((flags&0xe0)||disposal>3)bad();
                control={};control.dispose=static_cast<GifDispose>(disposal);
                control.user_input=(flags&2)!=0;control.delay_cs=static_cast<std::uint16_t>(c.word());
                auto t=c.byte();if(flags&1)control.transparent_index=static_cast<std::uint8_t>(t);
                if(c.byte()!=0)bad();pending=true;
            }else if(label==0xff){
                const auto size=c.byte();
                // An unknown application extension can be skipped as opaque subblocks.
                if(size!=11){if(size){(void)c.take(size);skipblocks(c);}continue;}
                auto id=c.take(11);
                auto name=std::string_view(reinterpret_cast<const char*>(id.data()),id.size());
                if(name=="NETSCAPE2.0"||name=="ANIMEXTS1.0"){
                    if(c.byte()!=3||c.byte()!=1)bad();
                    auto repeat=static_cast<std::uint16_t>(c.word());
                    if(!g.loop_count)g.loop_count=repeat;
                    if(c.byte()!=0)bad();
                }else skipblocks(c);
            }else if(label==0x01){
                // Plain Text is a graphic rendering block, not metadata.
                // Reject until text rendering and GCE semantics are supported.
                bad();
            }else skipblocks(c);
            continue;
        }
        if(tag!=0x2c||g.frames.size()>=4096)bad();
        GifFrame f=control;control={};pending=false;
        f.x=c.word();f.y=c.word();auto w=c.word(),h=c.word();
        // Expand a misdeclared logical screen before allocating the canvas.
        if(!w||!h||f.x+w>65535||f.y+h>65535)bad();
        const auto width=std::max(g.width,f.x+w),height=std::max(g.height,f.y+h);
        if(std::uint64_t(width)*height>pack::limit/4)bad();
        const auto count=std::size_t(w)*h;
        // Keep the poster immediately available. Large subsequent
        // opaque replacements can be presented directly from indices.
        const bool replacement=!g.frames.empty()&&!f.x&&!f.y&&w==g.width&&h==g.height&&
            !f.transparent_index&&count>=131072;
        // Keep transparent deltas indexed through disposal and composition.
        // The compositor can skip transparent runs without first producing
        // and subsequently rereading four bytes per covered pixel.
        bool delta=false;
#if defined(__APPLE__) && defined(CPV_ARM64)
        delta=viewer&&!g.frames.empty()&&f.transparent_index&&count>=16384&&!decode_policy.scalar;
#endif
        const bool indexed=delta||(indexedPoster&&g.frames.empty())||replacement||(retained>=8u*1024u*1024u&&count>=1024);
        auto flags=c.byte();if(flags&0x18)bad();
        std::vector<Pixel> local;if(flags&128)local=table(c,flags);
        const auto& palette=local.empty()?global:local;
        if(palette.empty())bad();
        const auto cost=indexed?count+256*sizeof(Pixel):count*4;
        // Keep a short prefix hot. Beyond it, own the original sub-blocks
        // and expand one indexed rectangle at a time, including interlace.
        const bool defer=viewer&&!g.frames.empty()&&retained+cost>(40u<<20);
        if(!defer&&cost>retainedLimit-retained)bad();
        auto min=c.byte();auto compressed=subblocks(c);
        f.image.width=w;f.image.height=h;f.palette=palette;
        if(defer){
            if(min<2||min>11||compressed.empty())bad();
            f.stream=std::make_shared<GifStream>(GifStream{std::move(compressed),min,flags});
            g.frames.push_back(std::move(f));
            g.width=width;g.height=height;
            continue;
        }
        pendingBytes+=compressed.size();
        jobs.push_back({g.frames.size(),std::move(compressed),min,flags,indexed});
        retained+=cost;g.frames.push_back(std::move(f));
        pendingPixels+=count;
        if(posterPrefix){
            if(!c.done())bad();
            g.width=width;g.height=height;
            flush(true);
            return;
        }
        if(!batch){
            try{flush();}catch(...){g.frames.pop_back();throw;}
        }else if(
#if defined(__APPLE__) && defined(CPV_ARM64)
                  // Small deltas share one dispatch. Keep the byte and
                  // pixel ceilings separate from this scheduling limit.
                  jobs.size()>=(viewer&&!decode_policy.scalar?36u:12u)||
#else
                  jobs.size()==12||
#endif
                  pendingBytes>=8u<<20||pendingPixels>=8u<<20){
            flush(c.b.size()-c.p==1&&c.b[c.p]==0x3b);
        }
        g.width=width;g.height=height;
    }
    bad();
}

Gif decode_gif_poster_prefix(View bytes,bool indexed){
    Gif g;parse_gif(bytes,g,true,false,indexed,true);return g;
}
Gif decode_gif(View bytes){
    Gif g;parse_gif(bytes,g);return g;
}

// Use only declared block boundaries. Do not search for separators in entropy
// data. A damaged logical screen is never used to allocate the output canvas.
Image recover_gif_frame(View bytes,std::uint64_t pixelLimit,unsigned axis,unsigned blocks,unsigned frames){
    if(bytes.size()<13||bytes.size()>pack::limit)bad();
    const std::string_view signature(reinterpret_cast<const char*>(bytes.data()),6);
    if(signature!="GIF87a"&&signature!="GIF89a")bad();
    Cursor c{bytes,6};
    const auto sw=c.word(),sh=c.word(),packed=c.byte();
    c.take(2);
    std::vector<Pixel> global;
    if(packed&128)global=table(c,packed);
    auto fits=[&](unsigned w,unsigned h){
        const auto n=std::uint64_t(w)*h;
        return n&&n<=pack::limit/4&&n<=pixelLimit&&w<=axis&&h<=axis;
    };
    unsigned transparent=256,dataBlocks=0;
    for(unsigned attempts=0;attempts<std::min(32u,frames)&&!c.done();){
        if(!blocks--)bad();
        const auto tag=c.byte();
        if(tag==0)continue; // Stray sub-block terminator at a known boundary.
        if(tag==0x21){
            if(c.byte()==0xf9){
                if(c.byte()!=4)bad();
                const auto flags=c.byte();c.take(2);
                const auto index=c.byte();transparent=(flags&1)?index:256;
                if(c.byte())bad();
            }else{
                while(const auto n=c.byte()){if(!blocks--)bad();c.take(n);}
            }
            continue;
        }
        if(tag!=0x2c)bad();
        ++attempts;
        const auto x=c.word(),y=c.word();
        auto w=c.word(),h=c.word();
        const auto flags=c.byte();
        std::vector<Pixel> local;
        if(flags&128)local=table(c,flags);
        const auto& palette=local.empty()?global:local;
        const auto minimum=c.byte();
        Bytes data;
        while(!c.done()){
            if(++dataBlocks>524288)bad();
            const auto n=c.byte();if(!n)break;
            auto part=c.take(std::min<std::size_t>(n,bytes.size()-c.p));
            data.insert(data.end(),part.begin(),part.end());
        }
        const unsigned skip=std::exchange(transparent,256u);
        if(!fits(w,h)){
            if(x||y||!fits(sw,sh)||w<sw||h<sh)continue;
            w=sw;h=sh;
        }
        if(minimum<2||minimum>11||palette.empty())continue;
        const auto count=std::size_t(w)*h;
        if(count>pixelLimit)bad();
        pixelLimit-=count;
        Bytes indices;
        try{indices=lzw(data,minimum,count,true);}
        catch(const std::runtime_error&){continue;}
        auto end=std::find_if(indices.begin(),indices.end(),[&](unsigned v){return v>=palette.size()&&v!=skip;});
        const unsigned rows=static_cast<unsigned>((end-indices.begin())/w);
        if(!rows){
            // A truncated first scanline has a known origin, including
            // interlaced GIFs. Only expose the contiguous decoded pixels.
            if(end==indices.begin())continue;
            w=static_cast<unsigned>(end-indices.begin());
            h=1;
        }
        const unsigned height=(flags&64)?h:std::max(1u,rows);
        Image image{w,height,Bytes(std::size_t(w)*height*4)};
        std::size_t i=0;
        auto row=[&](unsigned r){
            auto dst=image.pixels.data()+std::size_t(r)*w*4;
            for(unsigned col=0;col<w;++col){
                const auto v=indices[i++];
                if(v!=skip)std::copy_n(palette[v].data(),4,dst+4*col);
            }
        };
        if(flags&64){
            constexpr unsigned start[]={0,4,2,1},step[]={8,8,4,2};
            for(unsigned j=0;j<4;++j)for(unsigned r=start[j];r<h;r+=step[j]){
                if(i>=std::size_t(std::max(1u,rows))*w)return image;
                row(r);
                // Refine only the lines represented by this pass.
                auto first=image.pixels.data()+std::size_t(r)*w*4;
                for(unsigned k=1;k<(j?step[j]/2:8)&&r+k<h;++k)
                    std::copy_n(first,w*4,first+k*w*4);
            }
        }else for(unsigned r=0;r<height;++r)row(r);
        return image;
    }
    bad();
}
static Gif display_gif(View bytes,bool& partial,bool viewer){
    Gif g;partial=false;
    try{
        try {parse_gif(bytes,g,true,viewer);}
        catch(const std::runtime_error&){
            // Retry in order to recover only the fully decoded prefix.
            g={};parse_gif(bytes,g,false);
        }
    }
    catch(const std::runtime_error&){
        partial=true;
        if(g.frames.empty()){
            GifFrame f;f.image=recover_gif_frame(bytes,pack::limit/4,65535,65536,32);
            g={};g.width=f.image.width;g.height=f.image.height;
            g.frames.push_back(std::move(f));
        }
        // Play the intact prefix once. A damaged tail may contain missing frames.
        g.loop_count.reset();
    }
    return g;
}
Gif decode_gif_for_display(View b,bool& partial){return display_gif(b,partial,false);}
PreparedGif prepare_gif_viewer(View b,bool& partial){
    auto movie=display_gif(b,partial,true);
    return PreparedGif(std::move(movie),!partial&&!decode_policy.scalar);
}
}
