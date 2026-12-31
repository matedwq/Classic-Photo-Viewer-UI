#include "heif_parallel.hpp"
#include "deflate.hpp"
#include "decode_policy.hpp"
#include "apng.hpp"
#include "png.hpp"
#include "asset_pack.hpp"
#include <algorithm>
#include <array>
#include <stdexcept>
#include <utility>
namespace cpv {
namespace {
using pack::Bytes;using pack::View;
constexpr std::array<std::uint8_t,8> sig{137,80,78,71,13,10,26,10};
constexpr std::size_t retainedLimit=128u*1024u*1024u;
[[noreturn]] void bad(){throw std::runtime_error("invalid or unsupported APNG");}
std::uint32_t be32(View b,std::size_t p){
    if(p>b.size()||b.size()-p<4)bad();
    return (std::uint32_t(b[p])<<24)|(std::uint32_t(b[p+1])<<16)|(std::uint32_t(b[p+2])<<8)|b[p+3];
}
std::uint16_t be16(View b,std::size_t p){
    if(p>b.size()||b.size()-p<2)bad();
    return static_cast<std::uint16_t>((unsigned(b[p])<<8)|b[p+1]);
}
void put32(Bytes& b,std::uint32_t v){for(int i=24;i>=0;i-=8)b.push_back(static_cast<std::uint8_t>(v>>i));}
void set32(Bytes& b,std::size_t p,std::uint32_t v){for(unsigned i=0;i<4;++i)b[p+i]=static_cast<std::uint8_t>(v>>(24-8*i));}
constexpr std::uint32_t IHDR=0x49484452,PLTE=0x504c5445,TRNS=0x74524e53,IDAT=0x49444154,IEND=0x49454e44;
constexpr std::uint32_t ACTL=0x6163544c,FCTL=0x6663544c,FDAT=0x66644154;
void chunk(Bytes& b,std::uint32_t tag,View data){
    if(b.size()>pack::limit-12||data.size()>pack::limit-b.size()-12)bad();
    put32(b,static_cast<std::uint32_t>(data.size()));auto start=b.size();
    put32(b,tag);b.insert(b.end(),data.begin(),data.end());put32(b,image_crc32(View(b).subspan(start)));
}
}
bool has_apng_control(View b) noexcept{
    if(b.size()<sig.size()||!std::equal(sig.begin(),sig.end(),b.begin()))return false;
    for(std::size_t p=8;p<=b.size()&&b.size()-p>=12;){
        auto n=be32(b,p),t=be32(b,p+4);
        if(t==ACTL||t==FCTL||t==FDAT)return true;
        if(n>b.size()-p-12||t==IEND)return false;
        p+=std::size_t(n)+12;
    }
    return false;
}
struct ApngStream {
    Bytes header,data;
};
Image expand_apng_rectangle(const ApngFrame& f){
    if(!f.stream)bad();
    auto image=decode_png_frame(f.stream->header,f.stream->data);
    if(image.width!=f.image.width||image.height!=f.image.height)bad();
    return image;
}
static Apng parse_animation(View b,bool* recovery,bool firstOnly=false,bool batch=true,bool compact=false){
    if(b.size()<sig.size()||b.size()>pack::limit||!std::equal(sig.begin(),sig.end(),b.begin()))bad();
    Apng result;
    Bytes header,palette,transparency;
    // Workers join before the parser releases the input. A one-chunk
    // rectangle can borrow it. Join split streams only on the second chunk.
    struct Payload {
        View first;
        Bytes joined;
        View view()const{return first.empty()?View(joined):first;}
        bool empty()const{return view().empty();}
        std::size_t size()const{return view().size();}
        void materialize(){
            if(!first.empty()){
                joined.assign(first.begin(),first.end());
                first={};
            }
        }
    };
    Payload defaultData,frameData;
    bool havePalette=false,haveTransparency=false,haveActl=false,haveIdat=false,idatClosed=false,ended=false;
    bool defaultDecoded=false,active=false,frameUsesIdat=false;
    std::uint32_t declared=0;std::uint64_t nextSequence=0;
    std::size_t retained=0;
    View lastData,control;
    std::size_t pairSplit=0,pairEnd=0;
    ApngFrame frame;
    auto append=[](Payload& out,View data){
        if(data.size()>pack::limit-out.size())bad();
        if(data.empty())return;
        if(out.empty()){out.first=data;return;}
        if(!out.first.empty())out.joined.reserve(out.size()+data.size());
        out.materialize();
        out.joined.insert(out.joined.end(),data.begin(),data.end());
    };
    auto frame_header=[&](std::uint32_t w,std::uint32_t h){
        Bytes png(sig.begin(),sig.end()),ihdr=header;
        set32(ihdr,0,w);set32(ihdr,4,h);
        chunk(png,IHDR,ihdr);
        if(havePalette)chunk(png,PLTE,palette);
        if(haveTransparency)chunk(png,TRNS,transparency);
        chunk(png,IDAT,{});chunk(png,IEND,{});
        return png;
    };
    // The original IDAT and fdAT CRCs were checked on input. Let PNG
    // borrow the compressed frame, avoiding a second copy and two more
    // CRC passes. The zlib checksum and scanline validation are unchanged.
    auto expand=[&](std::uint32_t w,std::uint32_t h,Payload& compressed,AnimationRows* rows=nullptr,Bytes* scratch=nullptr){
        if(!w||!h||compressed.empty())bad();
        const auto count=std::uint64_t(w)*h;
        if(count>pack::limit/4||count>retainedLimit/4)bad();
        auto png=frame_header(w,h);
        const bool sequential=header[12]==0&&count>=131072&&w>=64&&h>=32&&h<=65536;
        Image im;
        if(rows&&sequential){
            bool sameRow=false;
            im=rows->collect(w,h,[&](const PngRow& sink){
                decode_png_frame(png,compressed.view(),&sink,&sameRow,scratch);
            },&sameRow);
        }else if(sequential&&!decode_policy.scalar){
            // Keep the eager API's full, owned BGRA surface. For linear
            // images initialize each byte once from a checked PNG row.
            im.width=w;im.height=h;
            im.pixels.reserve(count*4);
            PngRow sink=[&](View line){
                if(line.size()!=std::size_t(w)*4||im.pixels.size()>=count*4)bad();
                im.pixels.insert(im.pixels.end(),line.begin(),line.end());
            };
            decode_png_frame(png,compressed.view(),&sink,nullptr,scratch);
            if(im.pixels.size()!=count*4)bad();
        }else im=decode_png_frame(png,compressed.view());
        compressed={};
        return im;
    };
    auto decode=[&](std::uint32_t w,std::uint32_t h,Payload& compressed){
        if(std::uint64_t(w)*h>(retainedLimit-retained)/4)bad();
        auto im=expand(w,h,compressed);
        retained+=im.pixels.size();return im;
    };
    struct Job {std::size_t index; Payload data;};
    std::vector<Job> jobs;
    // Align batches with the available performance cores on Apple silicon.
    // Compressed data, retained bytes and the per-frame cap remain bounded.
#ifdef __APPLE__
    const unsigned lanes=arm_decode_capacity();
#elif defined(CPV_AMD64)
    // The retained-frame budget is charged at enqueue time. Each worker
    // borrows the checked payload and owns only its scanline history.
    constexpr unsigned lanes=6;
#else
    constexpr unsigned lanes=4;
#endif
    std::size_t buffered=0;
    // Per-animation storage only. A lane cannot be reused until its last
    // frame and any checksum worker have finished. Avoid retaining wide
    // rows. Front-load the larger rectangles without changing frame order.
    std::array<Bytes,6> history;
    auto flush=[&]{
        if(jobs.size()>lanes&&!decode_policy.serial){
            auto cost=[&](const Job& job){
                const auto& im=result.frames[job.index].image;
                return std::size_t(im.width)*im.height+job.data.size();
            };
            std::stable_sort(jobs.begin(),jobs.end(),[&](const Job& a,const Job& b){return cost(a)>cost(b);});
        }
        heif_parallel_for<true>(0,jobs.size(),lanes,[&](std::size_t i,unsigned slot){
            auto& job=jobs[i];
            auto& im=result.frames[job.index].image;
            // Apple presentation can consume the first full replacement
            // directly from the same independent runs as later frames.
#if defined(__APPLE__) && defined(CPV_ARM64)
            auto* rows=compact&&ended?&result.frames[job.index].rows:nullptr;
#else
            auto* rows=compact&&ended&&job.index?&result.frames[job.index].rows:nullptr;
#endif
            im=expand(im.width,im.height,job.data,rows,im.width<=8192?&history[slot]:nullptr);
        });
        jobs.clear();buffered=0;
    };
    // A first IDAT frame is independent too. Include it in the initial
    // batch so parsing the rest need not wait for a full serial decode.
    auto enqueue=[&](Payload& compressed){
        const auto w=frame.image.width,h=frame.image.height;
        // Charge the full retained size before starting any worker. Leave
        // exceptional frame layouts and prefix recovery on the serial path.
        const auto pixels=std::uint64_t(w)*h;
        // Keep the normal batch for short loops. Own the checked IDAT/fdAT
        // payloads for long timelines instead of dropping frames at 128 MiB.
        // A single rectangle is still subject to the normal PNG limits.
        if(compact&&batch&&!firstOnly&&!result.frames.empty()&&
           (pixels>(retainedLimit-retained)/4||
            ((declared>12||result.frames.size()>=12)&&retained+4*pixels>(32u<<20)))){
            if(compressed.empty()||pixels>pack::limit/4)bad();
            compressed.materialize();
            frame.stream=std::make_shared<ApngStream>(ApngStream{frame_header(w,h),std::move(compressed.joined)});
            compressed={};
            result.frames.push_back(std::move(frame));active=false;
            return true;
        }
        if(batch&&!firstOnly&&pixels>=65536&&pixels<=2097152&&compressed.size()<=8u<<20){
            if(pixels>(retainedLimit-retained)/4)bad();
            if(buffered+compressed.size()>12u<<20)flush();
            retained+=pixels*4;
            buffered+=compressed.size();
            jobs.push_back({result.frames.size(),std::move(compressed)});
            compressed={};
            result.frames.push_back(std::move(frame));active=false;
            // Leave a batch together for load balancing when all frame
            // payloads are borrowed. Keep a fixed ceiling on queued jobs.
            if(jobs.size()>=std::min(lanes*4u,16u)&&(!compact||result.frames.size()!=declared))flush();
            return true;
        }
        return false;
    };
    auto finishDefault=[&]{
        if(defaultDecoded)return;
        if(!haveIdat)bad();
        if(result.default_is_frame){
            if(!active||!frameUsesIdat)bad();
            if(!enqueue(defaultData)){
                frame.image=decode(frame.image.width,frame.image.height,defaultData);
                result.frames.push_back(std::move(frame));active=false;
            }
        }else result.poster=decode(result.width,result.height,defaultData);
        defaultDecoded=true;
    };
    auto finishFrame=[&]{
        if(!active)return;
        if(frameUsesIdat){finishDefault();return;}
        if(result.frames.size()>=(recovery?4096u:declared))bad();
        const auto w=frame.image.width,h=frame.image.height;
        if(!pairSplit&&enqueue(frameData))return;
        try{frame.image=decode(w,h,frameData);}
        catch(const std::runtime_error&){
            // Some encoders swap sequence numbers but leave the zlib
            // stream in correct file order. Prefer that order whenever
            // it decodes. Retry a transposed pair at most once.
            if(pairSplit&&pairEnd<=frameData.size()){
                frameData.materialize();
                auto first=frameData.joined.begin();
                std::rotate(first,first+pairSplit,first+pairEnd);
                frame.image=decode(w,h,frameData);
                result.frames.push_back(std::move(frame));active=false;
                return;
            }
            // Some broken encoders declare the wrong rectangle height.
            // Only accept complete RGBA rows from a verified zlib member.
            const std::size_t stride=1+4ull*w;
            if(!recovery||header[8]!=8||header[9]!=6||header[12]||stride*h>8u*1024*1024)throw;
            const auto size=deflate::inflate_zlib_bounded(frameData.view(),2*stride*h).size();
            if(!size||size%stride||size/stride==h)throw;
            frame.image=decode(w,static_cast<std::uint32_t>(size/stride),frameData);
            if(frame.image.height>h){
                frame.image.height=h;frame.image.pixels.resize(std::size_t(w)*h*4);
            }
            *recovery=true;
        }
        result.frames.push_back(std::move(frame));active=false;
    };
    auto sequence=[&](View payload){
        if(payload.size()<4||nextSequence>0xffffffffull)bad();
        if(be32(payload,0)!=nextSequence){
            if(!recovery)bad();
            *recovery=true;
        }
        ++nextSequence;
    };
    try{
    for(std::size_t p=8;p<b.size();){
        if(b.size()-p<12)bad();
        const std::size_t n=be32(b,p);
        if(n>0x7fffffffu||n>b.size()-p-12)bad();
        auto t=be32(b,p+4);auto data=b.subspan(p+8,n);
        if(image_crc32(b.subspan(p+4,n+4))!=be32(b,p+8+n))bad();
        for(unsigned i=0;i<4;++i){auto c=b[p+4+i];if(!((c>='A'&&c<='Z')||(c>='a'&&c<='z')))bad();}
        if(b[p+6]&32)bad();
        if(header.empty()&&t!=IHDR)bad();
        if(haveIdat&&t!=IDAT)idatClosed=true;
        if(firstOnly&&idatClosed){
            if(!result.default_is_frame)bad();
            finishDefault();return result;
        }
        switch(t){
        case IHDR:
            if(!header.empty()||n!=13)bad();
            result.width=be32(data,0);result.height=be32(data,4);
            if(!result.width||!result.height||std::uint64_t(result.width)*result.height>pack::limit/4)bad();
            header.assign(data.begin(),data.end());break;
        case PLTE:
            if(havePalette||haveIdat||haveTransparency||!n||n>768||n%3)bad();
            havePalette=true;palette.assign(data.begin(),data.end());break;
        case TRNS:
            if(haveTransparency||haveIdat||!n||n>256)bad();
            haveTransparency=true;transparency.assign(data.begin(),data.end());break;
        case ACTL:
            if(haveIdat||n!=8)bad();
            if(haveActl){
                if(!recovery||!std::equal(data.begin(),data.end(),control.begin()))bad();
                *recovery=true;break;
            }
            control=data;
            declared=be32(data,0);result.plays=be32(data,4);
            if(!declared||declared>4096){
                if(!recovery)bad();
                *recovery=true;declared=0;
            }
            haveActl=true;result.frames.reserve(declared);break;
        case FCTL:{
            if(n!=26)bad();
            if(!haveActl){
                if(!recovery||haveIdat||active)bad();
                *recovery=true;
            }
            pairSplit=pairEnd=0;lastData={};
            sequence(data);
            if(haveIdat)finishDefault();
            if(recovery&&active&&!frameUsesIdat&&frameData.empty()){
                active=false;*recovery=true;
            }
            finishFrame();
            if(result.frames.size()>=(recovery?4096u:declared))bad();
            auto w=be32(data,4),h=be32(data,8),x=be32(data,12),y=be32(data,16);
            if(!w||!h||x>result.width||y>result.height||w>result.width-x||h>result.height-y||data[24]>2||data[25]>1)bad();
            if(!haveIdat){
                if(result.default_is_frame||x||y)bad();
                if(w!=result.width||h!=result.height){
                    if(!recovery)bad();
                    *recovery=true;
                }
                result.default_is_frame=true;
            }
            frame={};frame.image.width=w;frame.image.height=h;frame.x=x;frame.y=y;
            frame.delay_num=be16(data,20);frame.delay_den=be16(data,22);
            if(!frame.delay_den)frame.delay_den=100;
            frame.dispose=static_cast<ApngDispose>(data[24]);frame.blend=static_cast<ApngBlend>(data[25]);
            // First-frame PREVIOUS is interpreted as BACKGROUND by APNG.
            if(result.frames.empty()&&frame.dispose==ApngDispose::previous)frame.dispose=ApngDispose::background;
            active=true;frameUsesIdat=!haveIdat;break;
        }
        case IDAT:
            if(!haveActl||idatClosed||defaultDecoded)bad();
            append(defaultData,data);haveIdat=true;break;
        case FDAT:
            if(!haveActl||!haveIdat||!active||frameUsesIdat||n<4)bad();
            if(recovery&&!lastData.empty()&&std::equal(data.begin(),data.end(),lastData.begin(),lastData.end())){
                *recovery=true;break;
            }
            sequence(data);
            if(recovery&&!pairEnd&&!lastData.empty()&&frameData.size()==lastData.size()-4&&
               be32(lastData,0)==nextSequence-1&&be32(data,0)==nextSequence-2){
                // A single transposed pair at the start of a frame.
                if(n-4>pack::limit-frameData.size())bad();
                pairSplit=frameData.size();pairEnd=pairSplit+n-4;
                *recovery=true;
            }
            append(frameData,data.subspan(4));
            lastData=data;break;
        case IEND:
            if(n||!haveActl||!haveIdat||p+12!=b.size())bad();
            finishDefault();finishFrame();
            if(result.frames.empty())bad();
            if(result.frames.size()!=declared){
                if(!recovery||result.frames.empty())bad();
                *recovery=true;
            }
            ended=true;break;
        default:if(!(b[p+4]&32))bad();break;
        }
        if(ended)break;
        p+=n+12;
    }
    if(!ended)bad();
    compact=compact&&retained>=(24u<<20)&&jobs.size()>=4&&
        std::all_of(result.frames.begin(),result.frames.end(),[&](const auto& f){
            return f.blend==ApngBlend::source&&!f.x&&!f.y&&
                   f.image.width==result.width&&f.image.height==result.height;
        });
    flush();
    }catch(const std::runtime_error&){
        // Only the display retry is serial. Every rectangle in its vector
        // has passed PNG decoding, including the zlib checksum. Never expose
        // placeholders from a failed parallel batch or replay a broken loop.
        if(!recovery||batch||firstOnly||!haveActl||!haveIdat)throw;
        if(active && (frameUsesIdat||!frameData.empty())){
            try{finishFrame();}catch(const std::runtime_error&){}
        }
        if(result.frames.empty())throw;
        result.plays=1;
        *recovery=true;
    }
    return result;
}
Apng decode_apng(View b){return parse_animation(b,nullptr);}
static Apng display_animation(View b,bool& recovered,bool compact){
    recovered=false;
    try{return parse_animation(b,&recovered,false,true,compact);}
    catch(const std::runtime_error&){
        recovered=false;
        return parse_animation(b,&recovered,false,false);
    }
}
Apng decode_apng_for_display(View b,bool& recovered){return display_animation(b,recovered,false);}
Apng prepare_apng_viewer(View b,bool& recovered){return display_animation(b,recovered,true);}
Image apng_first_rectangle(View b){
    bool recovered=false;
    auto a=parse_animation(b,&recovered,true);
    if(!a.default_is_frame||a.frames.empty())bad();
    auto& frame=a.frames.front().image;
    if(frame.width==a.width&&frame.height==a.height)return std::move(frame);
    Image out{a.width,a.height,Bytes(std::size_t(a.width)*a.height*4)};
    for(unsigned y=0;y<frame.height;++y)
        std::copy_n(frame.pixels.data()+std::size_t(y)*frame.width*4,frame.width*4,out.pixels.data()+std::size_t(y)*a.width*4);
    return out;
}
}
