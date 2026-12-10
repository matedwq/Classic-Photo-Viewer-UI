#include "webp_lossless.hpp"
#include <algorithm>
#include <array>
#include <stdexcept>
namespace cpv {
namespace {
using Bytes=std::span<const std::uint8_t>;
constexpr std::size_t limit=256u*1024u*1024u;
[[noreturn]] void bad(const char* s){throw std::runtime_error(s);}
class Bits {
    Bytes data_;
    std::size_t pos_{};
public:
    explicit Bits(Bytes d):data_(d){}
    unsigned read(unsigned n){
        if(n>24||pos_>data_.size()*8||n>data_.size()*8-pos_)bad("VP8L truncated bits");
        unsigned v=0;
        for(unsigned i=0;i<n;++i,++pos_)v|=unsigned((data_[pos_/8]>>(pos_%8))&1u)<<i;
        return v;
    }
};
// Canonical binary codes: bit arrival order is MSB-first for the code,
// even though fields are packed LSB-first in bytes.
class Prefix {
    std::array<unsigned,16> count_{},first_{},offset_{};
    std::vector<unsigned> symbols_;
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
    unsigned get(Bits& bits) const{
        if(single_>=0)return static_cast<unsigned>(single_);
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
            if(tokens>alphabet)bad("VP8L length token limit");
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
Image entropy(Bits& bits,unsigned w,unsigned h,bool main_image){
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
    std::vector<std::uint32_t> cache(cache_size);
    Image out{w,h,std::vector<std::uint8_t>(total*4)};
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
    while(pos<total){
        const unsigned id=group_map.empty()?0:group_map[(pos/w>>prefix_bits)*map_width+((pos%w)>>prefix_bits)];
        const auto& group=groups[id];
        const auto g=group.green.get(bits);
        if(g<256){
            const auto r=group.red.get(bits),b=group.blue.get(bits),a=group.alpha.get(bits);
            emit((a<<24)|(r<<16)|(g<<8)|b);
        }else if(g<280){
            const auto count=prefix_value(bits,g-256);
            const auto dist=distance(prefix_value(bits,group.distances.get(bits)),w);
            if(dist>pos||count>total-pos)bad("VP8L backward reference bounds");
            for(unsigned i=0;i<count;++i)emit(previous(pos-dist));
        }else{
            const auto i=g-280;
            if(i>=cache.size())bad("VP8L cache index");
            emit(cache[i]);
        }
    }
    return out;
}
}
Image decode_webp_lossless(std::span<const std::uint8_t> payload){
    if(payload.size()<6||payload.size()>limit||payload[0]!=0x2f)bad("VP8L header");
    Bits bits(payload.subspan(1));
    const auto w=bits.read(14)+1,h=bits.read(14)+1;
    (void)bits.read(1); // alpha hint, not a decoder switch
    if(bits.read(3))bad("VP8L version");
    if(std::uint64_t(w)*h>limit/4)bad("VP8L canvas budget");
    if(bits.read(1))bad("VP8L transforms deferred");
    return entropy(bits,w,h,true);
}
}
