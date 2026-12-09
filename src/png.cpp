#include "png.hpp"
#include "deflate.hpp"
#include <algorithm>
#include <array>
#include <cstdlib>
#include <stdexcept>
namespace cpv {
namespace {
using pack::View;using pack::Bytes;
[[noreturn]] void bad(){throw std::runtime_error("invalid or unsupported PNG");}
std::uint32_t be32(View b,std::size_t p){
    if(p>b.size()||b.size()-p<4)bad();
    return (std::uint32_t(b[p])<<24)|(std::uint32_t(b[p+1])<<16)|(std::uint32_t(b[p+2])<<8)|b[p+3];
}
std::uint32_t crc(View b){
    std::uint32_t c=0xffffffffu;
    for(auto v:b){c^=v;for(unsigned i=0;i<8;++i)c=(c>>1)^((c&1)?0xedb88320u:0);}
    return c^0xffffffffu;
}
unsigned paeth(int a,int b,int c){
    const int p=a+b-c,pa=std::abs(p-a),pb=std::abs(p-b),pc=std::abs(p-c);
    return static_cast<unsigned>(pa<=pb&&pa<=pc?a:pb<=pc?b:c);
}
}
Image decode_png(View b){
    constexpr std::array<std::uint8_t,8> sig{137,80,78,71,13,10,26,10};
    if(b.size()<8||b.size()>pack::limit||!std::equal(sig.begin(),sig.end(),b.begin()))bad();
    std::size_t p=8,w=0,h=0,channels=0;
    bool header=false,idat=false,closed=false,end=false,palette=false,transparent=false;
    std::array<unsigned,3> transparent_rgb{};
    Bytes stream;
    while(p<b.size()){
        if(b.size()-p<12)bad();
        std::size_t n=be32(b,p);if(n>b.size()-p-12)bad();
        auto t=be32(b,p+4);auto payload=b.subspan(p+8,n);
        if(crc(b.subspan(p+4,n+4))!=be32(b,p+8+n))bad();
        for(unsigned j=0;j<4;++j){auto c=b[p+4+j];if(!((c>='A'&&c<='Z')||(c>='a'&&c<='z')))bad();}
        if(b[p+6]&32)bad();
        if(!header&&t!=0x49484452u)bad();
        if(idat&&t!=0x49444154u)closed=true;
        switch(t){
        case 0x49484452u:
            if(header||n!=13)bad();
            w=be32(payload,0);h=be32(payload,4);channels=payload[9]==2?3:payload[9]==6?4:0;
            if(!w||!h||!channels||payload[8]!=8||payload[10]||payload[11]||payload[12])bad();
            if(w>(pack::limit-1)/channels||w>pack::limit/4||h>pack::limit/(w*channels+1)||h>pack::limit/(w*4))bad();
            header=true;break;
        case 0x504c5445u:
            if(palette||idat||transparent||!n||n>768||n%3)bad();
            palette=true;break;
        case 0x74524e53u:
            if(channels!=3||transparent||idat||n!=6)bad();
            for(unsigned i=0;i<3;++i){transparent_rgb[i]=(unsigned(payload[2*i])<<8)|payload[2*i+1];if(transparent_rgb[i]>255)bad();}
            transparent=true;break;
        case 0x49444154u:
            if(closed||n>pack::limit-stream.size())bad();
            stream.insert(stream.end(),payload.begin(),payload.end());idat=true;break;
        case 0x49454e44u:
            if(n||!idat||p+12!=b.size())bad();end=true;break;
        case 0x6163544cu:case 0x6663544cu:case 0x66644154u:bad();
        default:if(!(b[p+4]&32))bad();break;
        }
        if(end)break;
        p+=n+12;
    }
    if(!header||!idat||!end)bad();
    const std::size_t row=w*channels,stride=row+1;
    auto filtered=deflate::inflate_zlib(stream,h*stride);
    Image image{static_cast<std::uint32_t>(w),static_cast<std::uint32_t>(h),Bytes(w*h*4)};
    Bytes prev(row),current(row);
    for(std::size_t y=0;y<h;++y){
        const auto f=filtered[y*stride];if(f>4)bad();
        for(std::size_t x=0;x<row;++x){
            const unsigned a=x>=channels?current[x-channels]:0,bv=prev[x],c=x>=channels?prev[x-channels]:0;
            unsigned predictor=0;
            switch(f){case 1:predictor=a;break;case 2:predictor=bv;break;case 3:predictor=(a+bv)/2;break;case 4:predictor=paeth(a,bv,c);break;default:break;}
            current[x]=static_cast<std::uint8_t>(unsigned(filtered[y*stride+1+x])+predictor);
        }
        for(std::size_t x=0;x<w;++x){
            const auto s=x*channels,d=(y*w+x)*4;
            image.pixels[d]=current[s+2];image.pixels[d+1]=current[s+1];image.pixels[d+2]=current[s];
            image.pixels[d+3]=channels==4?current[s+3]:static_cast<std::uint8_t>(transparent&&current[s]==transparent_rgb[0]&&current[s+1]==transparent_rgb[1]&&current[s+2]==transparent_rgb[2]?0:255);
        }
        prev.swap(current);
    }
    return image;
}
}
