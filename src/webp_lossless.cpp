#include "webp_lossless.hpp"
#include "heif_parallel.hpp"
#include "animation_rows.hpp"
#include "build_architecture.hpp"
#ifdef CPV_ARM64
#include "arch/arm64/neon.hpp"
#endif
#include <algorithm>
#include <array>
#include <cstdlib>
#include <cstring>
#include <bit>
#include <utility>
#include <stdexcept>
namespace cpv {
namespace {
using Bytes=std::span<const std::uint8_t>;
constexpr std::size_t limit=256u*1024u*1024u;
[[noreturn]] void bad(const char* s){throw std::runtime_error(s);}
// A VP8L row can start at any bit boundary. Compare only the consumed
// symbols in little-endian order. Leave the short tail for the reader.
bool equal_bits(Bytes data,std::size_t a,std::size_t b,std::size_t n){
    if(n>data.size()*8-b||data.size()*8-b-n<64)return false;
    auto read=[&](std::size_t bit){
        std::uint64_t word;
        std::memcpy(&word,data.data()+bit/8,8);
        if constexpr(std::endian::native==std::endian::big)word=std::byteswap(word);
        return word>>(bit&7);
    };
    // Equal byte phase is common for repeated literal/run rows. Check
    // the interior in one pass without including bits of adjacent rows.
    if(((a^b)&7)==0&&n>=128){
        const auto head=(8-(a&7))&7;
        if(head&&((read(a)^read(b))&((1ull<<head)-1)))return false;
        const auto bytes=(n-head)/8;
        if(std::memcmp(data.data()+((a+head)>>3),data.data()+((b+head)>>3),bytes))return false;
        a+=head+8*bytes;b+=head+8*bytes;n-=head+8*bytes;
        if(!n)return true;
    }
#ifdef CPV_ARM64
    // Align the first row once. In the other row combine adjacent bytes
    // in parallel. The last shifted load needs one extra byte, covered
    // by the checked tail above. Only compare complete code bits.
    if(n>=256){
        const auto head=(8-(a&7))&7;
        if(head&&((read(a)^read(b))&((1ull<<head)-1)))return false;
        a+=head;b+=head;n-=head;
        const auto right=vdupq_n_s8(-int(b&7)),left=vdupq_n_s8(8-int(b&7));
        while(n>=256){
            auto* x=data.data()+a/8;
            auto* y=data.data()+b/8;
            auto diff=[&](unsigned off){
                auto lo=vshlq_u8(vld1q_u8(y+off),right);
                auto hi=vshlq_u8(vld1q_u8(y+off+1),left);
                return veorq_u8(vld1q_u8(x+off),vorrq_u8(lo,hi));
            };
            if(vmaxvq_u8(vorrq_u8(diff(0),diff(16))))return false;
            a+=256;b+=256;n-=256;
        }
    }
#endif
    // Different bit phases. Compare two full words at a time, carrying
    // the high bits from the next word. The initial tail check guarantees
    // a complete eight-byte lookahead for either row.
    if(n>=128){
        const auto sa=a&7,sb=b&7;
        const auto* x=data.data()+a/8;
        const auto* y=data.data()+b/8;
        auto word=[](const std::uint8_t* p){
            std::uint64_t v;std::memcpy(&v,p,8);
            return v;
        };
        auto vx=word(x),vy=word(y);
        while(n>=128){
            auto x1=word(x+8),x2=word(x+16),y1=word(y+8),y2=word(y+16);
            auto lo=(vx>>sa)|(sa?x1<<(64-sa):0);
            auto hi=(x1>>sa)|(sa?x2<<(64-sa):0);
            auto otherLo=(vy>>sb)|(sb?y1<<(64-sb):0);
            auto otherHi=(y1>>sb)|(sb?y2<<(64-sb):0);
            if((lo^otherLo)|(hi^otherHi))return false;
            vx=x2;vy=y2;x+=16;y+=16;
            n-=128;a+=128;b+=128;
        }
    }
    while(n>56){
        if((read(a)^read(b))&0x00ffffffffffffffull)return false;
        n-=56;a+=56;b+=56;
    }
    return !((read(a)^read(b))&((1ull<<n)-1));
}
class Bits {
    Bytes data_;
    std::size_t pos_{};
    std::uint64_t reservoir_{};
    unsigned available_{};
    void refill(unsigned n){
        if(data_.size()-pos_>=4){
            std::uint32_t word;
            std::memcpy(&word,data_.data()+pos_,4);
            if constexpr(std::endian::native==std::endian::big)word=std::byteswap(word);
            reservoir_|=std::uint64_t(word)<<available_;
            available_+=32;
            pos_+=4;
        }else while(available_<n&&pos_<data_.size()){
            reservoir_|=std::uint64_t(data_[pos_++])<<available_;
            available_+=8;
        }
    }
public:
    bool* recovered;
    explicit Bits(Bytes d,bool* status=nullptr):data_(d),recovered(status){}
    // At the final byte the high bits of a lookup may be zero. Only
    // consume the actual code length, checked against the physical input.
    bool window(std::uint64_t& word){
        // Three nine-bit prefixes fit after a single 32-bit refill.
        if(available_<27&&data_.size()-pos_>=4)refill(27);
        word=reservoir_;
        return available_>=27;
    }
    // The common four-channel literal can cross the 32-bit refill by
    // one bit. Never shift a refill past the 64-bit reservoir.
    std::uint64_t literal_window(){
        if(available_<=32&&data_.size()-pos_>=4)refill(32);
        return reservoir_;
    }
    unsigned available()const{return available_;}
    Bytes input()const{return data_;}
    std::size_t offset()const{return pos_*8-available_;}
    void resume(std::size_t offset){
        pos_=offset/8;
        reservoir_=0;
        available_=0;
        if(offset&7)read(unsigned(offset&7));
    }
    unsigned peek9(){
        if(available_<9)refill(9);
        return unsigned(reservoir_)&511;
    }
    void consume(unsigned n){
        if(n>available_)bad("VP8L truncated bits");
        reservoir_>>=n;available_-=n;
    }
    unsigned read(unsigned n){
        if(n>24)bad("VP8L bit width");
        if(available_<n)refill(n);
        auto value=unsigned(reservoir_)&((1u<<n)-1);
        consume(n);
        return value;
    }
};
// Canonical binary codes: bit arrival order is MSB-first for the code,
// even though fields are packed LSB-first in bytes.
class Prefix {
    std::array<unsigned,16> count_{},first_{},offset_{};
    std::vector<unsigned> symbols_;
    std::vector<std::uint16_t> short_;
    int single_=-1;
public:
    explicit Prefix(const std::vector<unsigned>& lengths){
        unsigned active=0;
        for(unsigned i=0;i<lengths.size();++i){
            const unsigned n=lengths[i];
            if(n>15)bad("VP8L code length");
            if(n){++count_[n];++active;single_=static_cast<int>(i);}
        }
        if(!active)bad("VP8L empty prefix tree");
        if(active==1){
            if(count_[1]!=1)bad("VP8L single code length");
            return;
        }
        single_=-1;
        int free=1;unsigned code=0,offset=0;
        for(unsigned n=1;n<=15;++n){
            free=2*free-static_cast<int>(count_[n]);
            if(free<0)bad("VP8L oversubscribed prefix");
            code=(code+count_[n-1])*2;
            first_[n]=code;offset_[n]=offset;offset+=count_[n];
        }
        if(free!=0)bad("VP8L incomplete prefix");
        symbols_.reserve(active);
        for(unsigned n=1;n<=15;++n)for(unsigned i=0;i<lengths.size();++i)
            if(lengths[i]==n)symbols_.push_back(i);
    }
    int fixed() const noexcept{return single_;}
    bool byte_symbols() const noexcept{return count_[8]==256&&symbols_.size()==256;}
    void accelerate(){
        if(single_>=0)return;
        short_.resize(512);
        for(unsigned n=1;n<=9;++n)for(unsigned i=0;i<count_[n];++i){
            unsigned code=first_[n]+i,lsb=0;
            for(unsigned j=0;j<n;++j)lsb=(lsb<<1)|((code>>j)&1);
            const auto entry=std::uint16_t(symbols_[offset_[n]+i]*16+n);
            for(unsigned k=lsb;k<512;k+=1u<<n)short_[k]=entry;
        }
    }
    // Zero denotes a long code. A single-symbol tree consumes no bits.
    bool short_symbol(std::uint64_t word,unsigned& used,unsigned& result) const{
        if(single_>=0){result=unsigned(single_);return true;}
        const auto entry=short_[(word>>used)&511];
        if(!entry)return false;
        used+=entry&15;
        result=entry>>4;
        return true;
    }
    unsigned get(Bits& bits) const{
        if(single_>=0)return static_cast<unsigned>(single_);
        if(!short_.empty()){
            const auto entry=short_[bits.peek9()];
            if(entry){bits.consume(entry&15);return entry>>4;}
        }
        unsigned code=0;
        for(unsigned n=1;n<=15;++n){
            code=2*code+bits.read(1);
            if(code>=first_[n]&&code-first_[n]<count_[n])
                return symbols_[offset_[n]+code-first_[n]];
        }
        bad("VP8L invalid prefix");
    }
};
Prefix read_prefix(Bits& bits,unsigned alphabet){
    std::vector<unsigned> lengths(alphabet);
    if(bits.read(1)){
        const auto count=1+bits.read(1);
        const auto wide=bits.read(1);
        const auto a=bits.read(wide?8:1);
        if(a>=alphabet)bad("VP8L simple symbol");
        lengths[a]=1;
        if(count==2){
            const auto b=bits.read(8);
            if(b>=alphabet)bad("VP8L simple symbol");
            lengths[b]=1; // duplicate symbols reduce to one leaf
        }
    }else{
        // Numeric order defined by the WebP lossless format specification.
        constexpr std::array<unsigned,19> order{17,18,0,1,2,3,4,5,16,6,7,8,9,10,11,12,13,14,15};
        std::vector<unsigned> cl(19);
        const unsigned n=4+bits.read(4);
        for(unsigned i=0;i<n;++i)cl[order[i]]=bits.read(3);
        const Prefix codes(cl);
        unsigned tokens=alphabet;
        if(bits.read(1)){
            const unsigned width=2+2*bits.read(3);
            tokens=2+bits.read(width);
            if(tokens>alphabet){
                if(!bits.recovered)bad("VP8L length token limit");
                // No more than one token per symbol can be consumed. Keep
                // all tree completeness, repeat bounds and symbol checks.
                tokens=alphabet;
                *bits.recovered=true;
            }
        }
        unsigned pos=0,previous=8;
        while(pos<alphabet&&tokens--){
            const auto v=codes.get(bits);
            if(v<16){
                lengths[pos++]=v;
                if(v)previous=v;
            }else{
                const unsigned extra=v==16?2:v==17?3:7;
                const unsigned run=(v==18?11:3)+bits.read(extra);
                if(run>alphabet-pos)bad("VP8L code length repeat");
                std::fill_n(lengths.begin()+pos,run,v==16?previous:0u);
                pos+=run;
            }
        }
    }
    return Prefix(lengths);
}
unsigned prefix_value(Bits& bits,unsigned code){
    if(code>=40)bad("VP8L prefix value");
    if(code<4)return code+1;
    const unsigned n=(code-2)/2;
    return ((2+(code&1))<<n)+bits.read(n)+1;
}
unsigned distance(unsigned code,unsigned width){
    // WebP format distance-code neighborhood (specification section 5.2.2).
    constexpr int xy[][2]={
        {0,1},{1,0},{1,1},{-1,1},{0,2},{2,0},{1,2},{-1,2},{2,1},{-2,1},
        {2,2},{-2,2},{0,3},{3,0},{1,3},{-1,3},{3,1},{-3,1},{2,3},{-2,3},
        {3,2},{-3,2},{0,4},{4,0},{1,4},{-1,4},{4,1},{-4,1},{3,3},{-3,3},
        {2,4},{-2,4},{4,2},{-4,2},{0,5},{3,4},{-3,4},{4,3},{-4,3},{5,0},
        {1,5},{-1,5},{5,1},{-5,1},{2,5},{-2,5},{5,2},{-5,2},{4,4},{-4,4},
        {3,5},{-3,5},{5,3},{-5,3},{0,6},{6,0},{1,6},{-1,6},{6,1},{-6,1},
        {2,6},{-2,6},{6,2},{-6,2},{4,5},{-4,5},{5,4},{-5,4},{3,6},{-3,6},
        {6,3},{-6,3},{0,7},{7,0},{1,7},{-1,7},{5,5},{-5,5},{7,1},{-7,1},
        {4,6},{-4,6},{6,4},{-6,4},{2,7},{-2,7},{7,2},{-7,2},{3,7},{-3,7},
        {7,3},{-7,3},{5,6},{-5,6},{6,5},{-6,5},{8,0},{4,7},{-4,7},{7,4},
        {-7,4},{8,1},{8,2},{6,6},{-6,6},{8,3},{5,7},{-5,7},{7,5},{-7,5},
        {8,4},{6,7},{-6,7},{7,6},{-7,6},{8,5},{7,7},{-7,7},{8,6},{8,7}};
    static_assert(sizeof(xy)/sizeof(xy[0])==120);
    if(!code)bad("VP8L zero distance");
    if(code>120)return code-120;
    return static_cast<unsigned>(std::max(1,xy[code-1][0]+xy[code-1][1]*static_cast<int>(width)));
}
struct PrefixGroup {
    Prefix green,red,blue,alpha,distances;
    PrefixGroup(Bits& bits,unsigned cache_size):
        green(read_prefix(bits,280+cache_size)),red(read_prefix(bits,256)),
        blue(read_prefix(bits,256)),alpha(read_prefix(bits,256)),distances(read_prefix(bits,40)){}
};
// Red, blue and alpha use complete 8-bit canonical alphabets.
inline std::uint32_t literal(unsigned v,unsigned green){
#if defined(__clang__) && defined(__aarch64__)
    // RBIT reverses both bit order and lane order. Restore
    // the BGRA byte order when inserting the green literal.
    auto reversed=__builtin_bitreverse32(v);
    return (((reversed&0xff00)<<16)|((reversed>>8)&0xff0000)|(green<<8)|((reversed>>16)&255));
#else
    v=((v&0x555555)<<1)|((v>>1)&0x555555);
    v=((v&0x333333)<<2)|((v>>2)&0x333333);
    v=((v&0x0f0f0f)<<4)|((v>>4)&0x0f0f0f);
    return (((v&0xff0000)<<8)|((v&255)<<16)|(green<<8)|((v>>8)&255));
#endif
}
Image entropy(Bits& bits,unsigned w,unsigned h,bool main_image,AnimationRows* compact=nullptr){
    const std::size_t total=std::size_t(w)*h;
    if(!w||!h||total>limit/4)bad("VP8L raster budget");
    unsigned cache_bits=0;
    if(bits.read(1)){
        cache_bits=bits.read(4);
        if(!cache_bits||cache_bits>11)bad("VP8L color cache bits");
    }
    const unsigned cache_size=cache_bits?1u<<cache_bits:0;
    unsigned prefix_bits=0,map_width=0,group_count=1;
    std::vector<std::uint16_t> group_map;
    if(main_image&&bits.read(1)){
        prefix_bits=2+bits.read(3);
        const unsigned block=1u<<prefix_bits;
        map_width=(w+block-1)/block;
        const unsigned map_height=(h+block-1)/block;
        // Entropy images contain no transform or meta-prefix marker.
        // This recursion is one level only: main_image=false.
        auto map=entropy(bits,map_width,map_height,false);
        group_map.resize(std::size_t(map_width)*map_height);
        for(std::size_t i=0;i<group_map.size();++i){
            const unsigned id=(unsigned(map.pixels[4*i+2])<<8)|map.pixels[4*i+1];
            group_map[i]=static_cast<std::uint16_t>(id);
            group_count=std::max(group_count,id+1);
        }
    }
    // Conservative implementation budget; the format permits 65536 groups.
    // Bound all declared groups, including unused indices, before allocation.
    constexpr unsigned max_groups=4096;
    constexpr std::uint64_t max_alphabet_work=16u*1024u*1024u;
    if(group_count>max_groups||
       std::uint64_t(group_count)*(280+cache_size+3*256+40)>max_alphabet_work)
        bad("VP8L prefix group budget");
    std::vector<PrefixGroup> groups;
    groups.reserve(group_count);
    for(unsigned i=0;i<group_count;++i)groups.emplace_back(bits,cache_size);
    // Cap the additional tables at 320 KiB. Preserve the canonical
    // decoder for longer codes, small maps and highly partitioned images.
    const bool accelerated=group_count<=64&&total>=group_count*256;
    if(accelerated)for(auto& group:groups){
        group.green.accelerate();group.red.accelerate();group.blue.accelerate();
        group.alpha.accelerate();group.distances.accelerate();
    }
    // A complete 8-bit channel codebook maps the reversed wire byte
    // directly to a literal. Reverse three byte lanes together.
    const bool byteChannels=group_count==1&&groups[0].red.byte_symbols()&&
        groups[0].blue.byte_symbols()&&groups[0].alpha.byte_symbols();
    std::vector<std::uint32_t> cache(cache_size);
    // A fixed left neighbour needs only the current row and the last
    // completed pixel. Append initialized rows once instead of zeroing
    // an entire animation surface before overwriting it.
    const bool fast=byteChannels&&accelerated&&!cache_bits&&!decode_policy.scalar;
    const bool rows=fast&&groups.front().distances.fixed()==1&&w>=128&&h>=4;
    Image out{w,h,{}};
    if(!rows||total<131072||total>(8u<<20)||h<32)compact=nullptr;
    if(!rows)out.pixels.resize(total*4);
    else if(!compact)out.pixels.reserve(total*4);
    std::size_t pos=0;
    auto emit=[&](std::uint32_t pixel){
        if(pos>=total)bad("VP8L raster overflow");
        for(unsigned k=0;k<4;++k)out.pixels[pos*4+k]=static_cast<std::uint8_t>(pixel>>(8*k));
        ++pos;
        if(cache_bits)cache[(std::uint32_t(0x1e35a7bdu*pixel))>>(32-cache_bits)]=pixel;
    };
    auto previous=[&](std::size_t at){
        std::uint32_t v=0;
        for(unsigned k=0;k<4;++k)v|=std::uint32_t(out.pixels[at*4+k])<<(8*k);
        return v;
    };
    try{
    // Consume complete literals and horizontal runs from an unaligned
    // window. Resume the checked reader at the first long code, other
    // distance or short tail, including a partially decoded final row.
    if(fast){
        const auto data=bits.input();
        auto at=bits.offset();
        const auto& group=groups.front();
        const bool horizontal=group.distances.fixed()==1;
        // For a fixed left-neighbour code a single table lookup can
        // consume the length prefix AND all its extra bits. A zero entry
        // leaves the next symbol for the checked decoder.
        struct Run {std::uint16_t base,mask;std::uint8_t shift,bits;};
        std::array<Run,512> runs{};
        if(horizontal)for(unsigned i=0;i<runs.size();++i){
            unsigned n=0,g;
            if(!group.green.short_symbol(i,n,g)||g<256||g>=280)continue;
            const unsigned code=g-256,extra=code<4?0:(code-2)/2;
            runs[i]={std::uint16_t(code<4?code+1:((2+(code&1))<<extra)+1),
                     std::uint16_t((1u<<extra)-1),std::uint8_t(n),std::uint8_t(n+extra)};
        }
        // A single prefix group, no colour cache and distance one mean
        // that each row starting with a literal has no external state.
        // Reuse the previous output only at a complete symbol boundary.
        auto rowStart=at;
        std::vector<std::uint8_t> line(rows?4*w:0);
        std::size_t begin=0;
        auto append=[&](unsigned count){
            if(compact){
                if(!compact->append_run(line,count,out))compact=nullptr;
            }else for(unsigned i=0;i<count;++i)out.pixels.insert(out.pixels.end(),line.begin(),line.end());
            begin+=std::size_t(w)*count;
        };
        bool independent=true;
        while(pos<total&&at/8+8<=data.size()){
            std::uint64_t word;
            std::memcpy(&word,data.data()+at/8,8);
            if constexpr(std::endian::native==std::endian::big)word=std::byteswap(word);
            word>>=at&7;
            unsigned used=0,g;
            if(!group.green.short_symbol(word,used,g))break;
            auto* dst=rows?line.data()+4*(pos-begin):out.pixels.data()+4*pos;
            std::uint32_t pixel;
            unsigned count=0;
            if(g<256){
                pixel=literal(unsigned(word>>used),g);
                count=1;used+=24;
                // A literal and a distance-one run fit together (at most
                // 9+24+9+10 bits, with at least 57 available). Peek without
                // committing the second code until its length is checked.
                if(horizontal){
                    const auto suffix=word>>used;
                    const auto run=runs[suffix&511];
                    count+=run.base+((unsigned(suffix)>>run.shift)&run.mask);
                    if(count>total-pos)break;
                    used+=run.bits;
                }
            }else{
                if(!horizontal||!pos||g>=280)break;
                if(at==rowStart)independent=false;
                const auto* prev=rows&&pos==begin?line.data()+4*(w-1):dst-4;
                std::memcpy(&pixel,prev,4);
            }
            if(g>=256){
                const unsigned code=g-256,extra=code<4?0:(code-2)/2;
                count+=code<4?code+1:
                    ((2+(code&1))<<extra)+(unsigned(word>>used)&((1u<<extra)-1))+1;
                if(count>total-pos)break;
                used+=extra;
            }
            // A run spanning rows is legal. Re-read the whole token on
            // the general path, before committing either symbol.
            if(rows&&count>w-(pos-begin))break;
#ifdef CPV_ARM64
            if(count>=4){
                const auto v=vreinterpretq_u8_u32(vdupq_n_u32(pixel));
                // Overlap the last store, never the next pixel or frame.
                unsigned j=0;
                for(;j+16<=count;j+=16){
                    vst1q_u8(dst+4*j,v);vst1q_u8(dst+4*j+16,v);
                    vst1q_u8(dst+4*j+32,v);vst1q_u8(dst+4*j+48,v);
                }
                if(j<count){
                    for(;j+4<count;j+=4)vst1q_u8(dst+4*j,v);
                    vst1q_u8(dst+4*(count-4),v);
                }
            }else
#endif
            for(unsigned j=0;j<count;++j)std::memcpy(dst+4*j,&pixel,4);
            pos+=count;
            at+=used;
            if(rows&&pos-begin==w){
                const auto length=at-rowStart;
                unsigned copies=1;
                if(independent&&length<=std::size_t(w)*16){
                    // Equal rows repeat their bit phase after 1, 2, 4 or
                    // 8 copies. Compare an already verified aligned prefix
                    // in bulk, halving at the end of a run. No guessed bits.
                    const unsigned period=8u>>std::min(3,std::countr_zero(length));
                    while(pos<total){
                        unsigned batch=std::min<unsigned>(copies,(total-pos)/w);
                        if(batch>=period)batch-=batch%period;
                        while(batch>1&&!equal_bits(data,rowStart,at,length*batch))batch/=2;
                        if(!batch||(batch==1&&!equal_bits(data,rowStart,at,length)))break;
                        copies+=batch;
                        pos+=std::size_t(batch)*w;at+=length*batch;
                    }
                }
                append(copies);
                rowStart=at;independent=true;
            }
        }
        bits.resume(at);
        // A fixed distance of one also permits a checked short tail to
        // finish into the row buffer. Carry the last pixel across rows.
        if(compact&&pos<total){
            std::uint32_t last=0;
            if(pos)std::memcpy(&last,line.data()+4*(pos==begin?w-1:pos-begin-1),4);
            while(pos<total){
                const auto g=group.green.get(bits);
                unsigned count=1;
                if(g<256)last=literal(bits.read(24),g);
                else{
                    if(!pos||g>=280)bad("VP8L horizontal code");
                    count=prefix_value(bits,g-256);
                    if(count>total-pos)bad("VP8L horizontal run");
                }
                for(unsigned j=0;j<count;++j){
                    std::memcpy(line.data()+4*(pos-begin),&last,4);
                    if(++pos-begin==w)append(1);
                }
            }
        }
        if(rows&&pos<total){
            out.pixels.insert(out.pixels.end(),line.data(),line.data()+4*(pos-begin));
            out.pixels.resize(total*4);
        }
    }
    while(pos<total){
        const unsigned id=group_map.empty()?0:group_map[(pos/w>>prefix_bits)*map_width+((pos%w)>>prefix_bits)];
        const auto& group=groups[id];
        unsigned g=0;
        bool haveGreen=false;
        if(byteChannels && accelerated){
            auto window=bits.literal_window();
            unsigned used=0,green;
            bool found=group.green.short_symbol(window,used,green);
            if(found && green<256 && used+24<=bits.available()){
                unsigned v=unsigned(window>>used);
                bits.consume(used+24);
                emit(literal(v,green));
                continue;
            }
            // Matches and cache hits use the same green alphabet. Do not
            // perform a second tree traversal after a successful look-up.
            if(found && used<=bits.available()){
                g=green;
                bits.consume(used);
                haveGreen=true;
            }
        }
        if(!haveGreen)g=group.green.get(bits);
        if(g<256){
            std::uint64_t word;
            unsigned used=0,r,b,a;
            if(byteChannels){
                unsigned codes=bits.read(24);
                codes=((codes&0x555555)<<1)|((codes>>1)&0x555555);
                codes=((codes&0x333333)<<2)|((codes>>2)&0x333333);
                codes=((codes&0x0f0f0f)<<4)|((codes>>4)&0x0f0f0f);
                r=codes&255;b=(codes>>8)&255;a=codes>>16;
            }else if(accelerated&&bits.window(word)&&group.red.short_symbol(word,used,r)
                &&group.blue.short_symbol(word,used,b)&&group.alpha.short_symbol(word,used,a)){
                bits.consume(used);
            }else{
                r=group.red.get(bits);b=group.blue.get(bits);a=group.alpha.get(bits);
            }
            emit((a<<24)|(r<<16)|(g<<8)|b);
        }else if(g<280){
            const auto count=prefix_value(bits,g-256);
            const auto dist=distance(prefix_value(bits,group.distances.get(bits)),w);
            if(dist>pos||count>total-pos)bad("VP8L backward reference bounds");
            if(!cache_bits&&(count>=4||dist==1)){
                // Grow a contiguous run from the already emitted prefix.
                // Double the usable source each time without overlapping.
                auto dst=out.pixels.data()+4*pos;
                if(dist==1){
                    std::uint32_t pixel;
                    std::memcpy(&pixel,dst-4,4);
                    for(unsigned i=0;i<count;++i)std::memcpy(dst+4*i,&pixel,4);
                }else for(unsigned done=0;done<count;){
                    unsigned n=std::min(dist+done,count-done);
                    std::memcpy(dst+4*done,dst-4*dist,4*n);
                    done+=n;
                }
                pos+=count;
            }else for(unsigned i=0;i<count;++i)emit(previous(pos-dist));
        }else{
            const auto i=g-280;
            if(i>=cache.size())bad("VP8L cache index");
            emit(cache[i]);
        }
    }
    }catch(const std::runtime_error&){
        // Transform maps must be complete. Only the main raster can end
        // early, and only whole rows are safe to feed to inverse transforms.
        if(!bits.recovered||!main_image||pos<w)throw;
        *bits.recovered=true;
        out.height=static_cast<unsigned>(pos/w);
        out.pixels.resize(std::size_t(w)*out.height*4);
    }
    return out;
}
// All intermediate and final rasters use the same top-down straight BGRA layout.
using Pixel=std::array<int,4>;
Pixel at(const Image& im,std::size_t i){
    Pixel p{};for(unsigned k=0;k<4;++k)p[k]=im.pixels[i*4+k];return p;
}
void store(Image& im,std::size_t i,const Pixel& p){
    for(unsigned k=0;k<4;++k)im.pixels[i*4+k]=static_cast<std::uint8_t>(p[k]);
}
Pixel average(const Pixel& a,const Pixel& b){
    Pixel p{};for(unsigned k=0;k<4;++k)p[k]=(a[k]+b[k])/2;return p;
}
Pixel predict(unsigned mode,const Pixel& l,const Pixel& t,const Pixel& tl,const Pixel& tr){
    switch(mode){
    case 0:return {0,0,0,255};
    case 1:return l;case 2:return t;case 3:return tr;case 4:return tl;
    case 5:return average(average(l,tr),t);
    case 6:return average(l,tl);
    case 7:return average(l,t);
    case 8:return average(tl,t);
    case 9:return average(t,tr);
    case 10:return average(average(l,tl),average(t,tr));
    case 11:{
        int dl=0,dt=0;
        for(unsigned k=0;k<4;++k){dl+=std::abs(t[k]-tl[k]);dt+=std::abs(l[k]-tl[k]);}
        return dl<dt?l:t;
    }
    case 12:{
        Pixel p{};for(unsigned k=0;k<4;++k)p[k]=std::clamp(l[k]+t[k]-tl[k],0,255);return p;
    }
    case 13:{
        auto p=average(l,t);
        for(unsigned k=0;k<4;++k)p[k]=std::clamp(p[k]+(p[k]-tl[k])/2,0,255);
        return p;
    }
    default:bad("VP8L predictor mode");
    }
}
int signed_byte(int x){return x<128?x:x-256;}
int delta(int coefficient,int value){
    const int p=signed_byte(coefficient)*signed_byte(value);
    // Explicit floor division, independent of signed shift implementation.
    return p>=0?p/32:-((-p+31)/32);
}
struct Transform{
    unsigned type{},width{},bits{};
    Image data;
};
void inverse(Image& im,const Transform& tr){
    const auto w=im.width,h=im.height;
    if(tr.type==3){
        const unsigned bundle=1u<<tr.bits;
        const unsigned index_bits=8u/bundle,mask=(1u<<index_bits)-1;
        if(w!=(tr.width+bundle-1)/bundle)bad("VP8L palette width");
        Image expanded{tr.width,h,std::vector<std::uint8_t>(std::size_t(tr.width)*h*4)};
        for(unsigned y=0;y<h;++y)for(unsigned x=0;x<tr.width;++x){
            const unsigned packed=im.pixels[(std::size_t(y)*w+(x>>tr.bits))*4+1];
            const unsigned id=(packed>>((x&(bundle-1))*index_bits))&mask;
            // Out-of-range entries are transparent black by specification.
            if(id<tr.data.width)store(expanded,std::size_t(y)*tr.width+x,at(tr.data,id));
        }
        im=std::move(expanded);
        return;
    }
    if(w!=tr.width)bad("VP8L transform width");
    if(tr.type==2){
        std::size_t i=0;
#ifdef CPV_ARM64
        // VP8L channel addition wraps modulo 256, including alpha images.
        if(!decode_policy.scalar)for(;i+64<=im.pixels.size();i+=64){
            auto p=vld4q_u8(im.pixels.data()+i);
            p.val[0]=vaddq_u8(p.val[0],p.val[1]);
            p.val[2]=vaddq_u8(p.val[2],p.val[1]);
            vst4q_u8(im.pixels.data()+i,p);
        }
#endif
        for(;i<im.pixels.size();i+=4){
            im.pixels[i]=static_cast<std::uint8_t>(im.pixels[i]+im.pixels[i+1]);
            im.pixels[i+2]=static_cast<std::uint8_t>(im.pixels[i+2]+im.pixels[i+1]);
        }
        return;
    }
    // Colour coefficients are constant within a block. Reconstruct red
    // before blue. Unlike spatial prediction, rows here are independent.
    if(tr.type==1&&!decode_policy.scalar){
        const auto block=1u<<tr.bits;
        heif_parallel_for(0,h,std::size_t(w)*h>=262144?4:1,[&](std::size_t y){
            auto* p=im.pixels.data()+4*y*w;
            auto* coeff=tr.data.pixels.data()+4*(y>>tr.bits)*tr.data.width;
            for(unsigned left=0;left<w;left+=block,coeff+=4){
                const int gr=signed_byte(coeff[0]),gb=signed_byte(coeff[1]),rb=signed_byte(coeff[2]);
                const unsigned count=std::min(block,w-left);
                // Signed right shift in C++23 rounds towards negative infinity.
                for(unsigned j=0;j<count;++j,p+=4){
                    const int green=signed_byte(p[1]);
                    p[2]=std::uint8_t(p[2]+((gr*green)>>5));
                    p[0]=std::uint8_t(p[0]+((gb*green)>>5)+((rb*signed_byte(p[2]))>>5));
                }
            }
        });
        return;
    }
    for(unsigned y=0;y<h;++y)for(unsigned x=0;x<w;++x){
        const auto i=std::size_t(y)*w+x;
        const auto m=at(tr.data,std::size_t(y>>tr.bits)*tr.data.width+(x>>tr.bits));
        auto p=at(im,i);
        if(tr.type==1){
            const auto red=static_cast<std::uint8_t>(p[2]+delta(m[0],p[1]));
            p[0]+=delta(m[1],p[1])+delta(m[2],red);p[2]=red;
        }else{
            Pixel q;
            if(!x&&!y)q={0,0,0,255};
            else if(!y)q=at(im,i-1);
            else if(!x)q=at(im,i-w);
            else{
                // The rightmost column uses the already reconstructed first
                // pixel of the current row as its top-right neighbor.
                const auto right=x+1<w?i-w+1:std::size_t(y)*w;
                q=predict(static_cast<unsigned>(m[1]),at(im,i-1),at(im,i-w),at(im,i-w-1),at(im,right));
            }
            for(unsigned k=0;k<4;++k)p[k]+=q[k];
        }
        store(im,i,p);
    }
}
}
namespace {
Image decode_stream(Bits& bits,unsigned w,unsigned h,AnimationRows* rows=nullptr){
    if(!w||!h||w>16384||h>16384)bad("VP8L stream geometry");
    if(std::uint64_t(w)*h>limit/4)bad("VP8L canvas budget");
    std::vector<Transform> transforms;
    unsigned current_width=w,seen=0;
    while(bits.read(1)){
        const unsigned type=bits.read(2);
        if(seen&(1u<<type))bad("VP8L duplicate transform");
        seen|=1u<<type;
        Transform tr;tr.type=type;tr.width=current_width;
        if(type<2){
            tr.bits=2+bits.read(3);
            const unsigned block=1u<<tr.bits;
            tr.data=entropy(bits,(current_width+block-1)/block,(h+block-1)/block,false);
            if(type==0)for(std::size_t i=1;i<tr.data.pixels.size();i+=4)
                if(tr.data.pixels[i]>13)bad("VP8L predictor mode");
        }else if(type==3){
            const unsigned colors=1+bits.read(8);
            tr.bits=colors<=2?3:colors<=4?2:colors<=16?1:0;
            tr.data=entropy(bits,colors,1,false);
            for(std::size_t i=4;i<tr.data.pixels.size();++i)
                tr.data.pixels[i]=static_cast<std::uint8_t>(tr.data.pixels[i]+tr.data.pixels[i-4]);
            current_width=(current_width+(1u<<tr.bits)-1)>>tr.bits;
        }
        transforms.push_back(std::move(tr));
    }
    auto out=entropy(bits,current_width,h,true,transforms.empty()?rows:nullptr);
    for(auto i=transforms.rbegin();i!=transforms.rend();++i)inverse(out,*i);
    if(out.width!=w||out.height>h||(out.height!=h&&!bits.recovered))bad("VP8L reconstructed dimensions");
    return out;
}
}
static Image lossless(Bytes payload,bool* partial,AnimationRows* rows=nullptr){
    if(payload.size()<6||payload.size()>limit||payload[0]!=0x2f)bad("VP8L header");
    Bits bits(payload.subspan(1),partial);
    const auto w=bits.read(14)+1,h=bits.read(14)+1;
    (void)bits.read(1); // alpha hint, not a decoder switch
    if(bits.read(3))bad("VP8L version");
    return decode_stream(bits,w,h,rows);
}
Image decode_webp_lossless(Bytes payload,AnimationRows* rows){return lossless(payload,nullptr,rows);}
Image decode_webp_lossless_for_display(Bytes payload,bool& partial){
    partial=false;
    return lossless(payload,&partial);
}
Image decode_webp_lossless_stream(std::span<const std::uint8_t> payload,unsigned w,unsigned h){
    if(payload.empty()||payload.size()>limit)bad("VP8L stream size");
    Bits bits(payload);
    return decode_stream(bits,w,h);
}
}
