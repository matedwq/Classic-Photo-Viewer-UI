#include "tiff.hpp"
#include <algorithm>
#include <array>
#include <map>
#include <stdexcept>
namespace cpv {
namespace {
using View=std::span<const std::uint8_t>;
constexpr std::size_t limit=256u*1024u*1024u;
[[noreturn]] void bad(){throw std::runtime_error("invalid or unsupported TIFF");}
struct Reader {
    View b;bool little;
    View at(std::size_t p,std::size_t n) const {
        if(p>b.size()||n>b.size()-p)bad();
        return b.subspan(p,n);
    }
    std::uint16_t u16(std::size_t p) const {
        auto v=at(p,2);
        return static_cast<std::uint16_t>(little?(unsigned(v[0])|(unsigned(v[1])<<8)):(unsigned(v[1])|(unsigned(v[0])<<8)));
    }
    std::uint32_t u32(std::size_t p) const {
        auto v=at(p,4);std::uint32_t result=0;
        for(unsigned i=0;i<4;++i)result|=std::uint32_t(v[little?i:3-i])<<(8*i);
        return result;
    }
};
struct Entry {unsigned type;std::uint32_t count;std::size_t value;};
}
Image decode_tiff(View bytes){
    if(bytes.size()<8||bytes.size()>limit)bad();
    const bool little=bytes[0]=='I'&&bytes[1]=='I';
    if(!little&&!(bytes[0]=='M'&&bytes[1]=='M'))bad();
    const Reader r{bytes,little};
    if(r.u16(2)!=42)bad(); // BigTIFF is a separate planned step.
    const std::size_t ifd=r.u32(4);
    if(ifd<8||ifd%2)bad();
    const auto n=r.u16(ifd);
    if(!n||n>4096)bad();
    (void)r.at(ifd+2,std::size_t(n)*12+4);
    std::map<unsigned,Entry> entries;
    for(unsigned i=0;i<n;++i){
        const auto p=ifd+2+std::size_t(i)*12;
        const auto tag=r.u16(p);
        if(!entries.emplace(tag,Entry{r.u16(p+2),r.u32(p+4),p+8}).second)bad();
    }
    // First page only; do not follow or allocate further IFDs.
    const auto next=r.u32(ifd+2+std::size_t(n)*12);
    if(next&&(next<8||next%2||next==ifd||std::size_t(next)>bytes.size()-2))bad();
    auto values=[&](unsigned tag,std::size_t count)->std::vector<std::uint32_t>{
        const auto i=entries.find(tag);
        if(i==entries.end())bad();
        const auto& e=i->second;
        if(!count||e.count!=count||(e.type!=3&&e.type!=4))bad();
        const std::size_t size=e.type==3?2:4;
        if(count>limit/size)bad();
        const auto total=count*size;
        const std::size_t p=total<=4?e.value:r.u32(e.value);
        (void)r.at(p,total);
        std::vector<std::uint32_t> v;v.reserve(count);
        for(std::size_t k=0;k<count;++k)v.push_back(size==2?r.u16(p+k*size):r.u32(p+k*size));
        return v;
    };
    auto scalar=[&](unsigned tag,std::uint32_t fallback,bool required=false){
        if(!entries.contains(tag)){if(required)bad();return fallback;}
        return values(tag,1).front();
    };
    const auto w=scalar(256,0,true),h=scalar(257,0,true);
    if(!w||!h||std::uint64_t(w)*h>limit/4)bad();
    const auto photo=scalar(262,0,true),spp=scalar(277,1);
    if(!((photo<=1&&spp==1)||(photo==2&&spp==3)))bad();
    if(scalar(259,1)!=1||scalar(274,1)!=1||scalar(284,1)!=1||scalar(266,1)!=1||
       scalar(317,1)!=1||entries.contains(338)||entries.contains(322)||entries.contains(323)||
       entries.contains(324)||entries.contains(325))bad();
    // Missing BitsPerSample defaults to 1 in TIFF, outside this 8-bit scope.
    for(auto bits:values(258,spp))if(bits!=8)bad();
    if(entries.contains(339))for(auto format:values(339,spp))if(format!=1)bad();
    const auto rows=scalar(278,0xffffffffu);
    if(!rows)bad();
    const std::size_t strips=(std::uint64_t(h)+rows-1)/rows;
    // Bound metadata allocations independently of the decoded pixel budget.
    if(strips>1048576)bad();
    const auto offsets=values(273,strips),counts=values(279,strips);
    std::uint32_t y=0;
    for(std::size_t s=0;s<strips;++s){
        auto nr=std::min(rows,h-y);
        const auto size=std::size_t(w)*nr*spp;
        if(counts[s]!=size)bad();
        (void)r.at(offsets[s],size);
        y+=nr;
    }
    Image out{w,h,std::vector<std::uint8_t>(std::size_t(w)*h*4)};
    y=0;
    for(std::size_t s=0;s<strips;++s){
        const auto nr=std::min(rows,h-y);
        auto raw=r.at(offsets[s],counts[s]);
        for(std::size_t i=0;i<std::size_t(w)*nr;++i){
            auto* d=out.pixels.data()+(std::size_t(y)*w+i)*4;
            if(spp==3){d[0]=raw[i*3+2];d[1]=raw[i*3+1];d[2]=raw[i*3];}
            else {auto v=raw[i];if(photo==0)v=static_cast<std::uint8_t>(255-v);d[0]=d[1]=d[2]=v;}
            d[3]=255;
        }
        y+=nr;
    }
    return out;
}
}
