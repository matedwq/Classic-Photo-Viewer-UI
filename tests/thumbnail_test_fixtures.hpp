#pragma once
#include <algorithm>
#include <cstdint>
#include <span>
#include <vector>
namespace thumbnail_fixture {
using Bytes=std::vector<std::uint8_t>;
inline void le(Bytes& b,std::size_t p,std::uint32_t n,unsigned size=4){for(unsigned i=0;i<size;++i)b[p+i]=static_cast<std::uint8_t>(n>>(8*i));}
inline void be(Bytes& b,std::uint32_t n){for(int i=3;i>=0;--i)b.push_back(static_cast<std::uint8_t>(n>>(8*i)));}
inline Bytes bmp(unsigned width=3,unsigned height=2){
    Bytes b(54+std::size_t(width)*height*4);b[0]='B';b[1]='M';le(b,2,static_cast<std::uint32_t>(b.size()));le(b,10,54);le(b,14,40);
    le(b,18,width);le(b,22,0u-height);le(b,26,1,2);le(b,28,32,2);
    for(std::size_t i=54;i<b.size();i+=4){b[i]=12;b[i+1]=34;b[i+2]=56;b[i+3]=0;}
    return b;
}
inline void marker(Bytes& b,unsigned type,std::span<const std::uint8_t> payload){
    b.push_back(255);b.push_back(static_cast<std::uint8_t>(type));const auto n=payload.size()+2;
    b.push_back(static_cast<std::uint8_t>(n>>8));b.push_back(static_cast<std::uint8_t>(n));b.insert(b.end(),payload.begin(),payload.end());
}
inline Bytes jpeg(unsigned width,unsigned height){
    Bytes b{255,216};Bytes q(65,8);q[0]=0;marker(b,0xdb,q);
    const Bytes frame{8,static_cast<std::uint8_t>(height>>8),static_cast<std::uint8_t>(height),
        static_cast<std::uint8_t>(width>>8),static_cast<std::uint8_t>(width),1,1,0x11,0};marker(b,0xc0,frame);
    Bytes dc(18);dc[1]=1;Bytes ac(18);ac[0]=0x10;ac[1]=1;dc.insert(dc.end(),ac.begin(),ac.end());marker(b,0xc4,dc);
    const Bytes scan{1,1,0,0,63,0};marker(b,0xda,scan);
    const auto bits=std::size_t((width+7)/8)*((height+7)/8)*2;
    b.insert(b.end(),bits/8,0);
    if(bits%8)b.push_back(static_cast<std::uint8_t>((1u<<(8-bits%8))-1));
    b.insert(b.end(),{255,217});return b;
}
inline std::uint32_t crc(std::span<const std::uint8_t> data){
    std::uint32_t result=~0u;for(auto v:data){result^=v;for(unsigned k=0;k<8;++k)result=(result>>1)^(0xedb88320u&static_cast<std::uint32_t>(-static_cast<std::int32_t>(result&1)));}return ~result;
}
inline void chunk(Bytes& b,const char* type,const Bytes& payload){
    be(b,static_cast<std::uint32_t>(payload.size()));const auto start=b.size();
    for(unsigned i=0;i<4;++i)b.push_back(static_cast<std::uint8_t>(type[i]));
    b.insert(b.end(),payload.begin(),payload.end());be(b,crc(std::span(b).subspan(start)));
}
inline Bytes png(){
    // 3x2 RGBA: opaque red, hidden transparent blue, half green;
    // half white, opaque black, quarter cyan. Stored DEFLATE, no encoder.
    const Bytes scan{0,255,0,0,255,0,0,255,0,0,255,0,128,
                    0,255,255,255,128,0,0,0,255,0,255,255,64};
    Bytes z{0x78,1,1,static_cast<std::uint8_t>(scan.size()),0,static_cast<std::uint8_t>(255-scan.size()),255};
    z.insert(z.end(),scan.begin(),scan.end());std::uint32_t a=1,c=0;for(auto v:scan){a=(a+v)%65521;c=(c+a)%65521;}be(z,(c<<16)|a);
    Bytes b{137,80,78,71,13,10,26,10},header;be(header,3);be(header,2);header.insert(header.end(),{8,6,0,0,0});
    chunk(b,"IHDR",header);chunk(b,"IDAT",z);chunk(b,"IEND",{});return b;
}
inline Bytes exif(unsigned orientation,const Bytes& preview={},unsigned preview_orientation=1){
    // IFD0 orientation and optional JPEG-compressed IFD1 preview.
    const std::size_t second=26,data=80;
    Bytes b(preview.empty()?26:data+preview.size());b[0]=b[1]='I';le(b,2,42,2);le(b,4,8);
    le(b,8,1,2);le(b,10,274,2);le(b,12,3,2);le(b,14,1);le(b,18,orientation,2);
    if(!preview.empty()){
        le(b,22,static_cast<unsigned>(second));le(b,second,4,2);
        const unsigned tags[]{259,274,513,514},values[]{6,preview_orientation,static_cast<unsigned>(data),static_cast<unsigned>(preview.size())};
        for(unsigned i=0;i<4;++i){const auto p=second+2+i*12;le(b,p,tags[i],2);le(b,p+2,i<2?3:4,2);le(b,p+4,1);le(b,p+8,values[i],i<2?2:4);}
        std::copy(preview.begin(),preview.end(),b.begin()+data);
    }
    return b;
}
inline Bytes jpeg_exif(Bytes jpeg,unsigned orientation,const Bytes& preview={},unsigned preview_orientation=1){
    Bytes payload{'E','x','i','f',0,0};const auto metadata=exif(orientation,preview,preview_orientation);
    payload.insert(payload.end(),metadata.begin(),metadata.end());Bytes segment;marker(segment,0xe1,payload);
    jpeg.insert(jpeg.begin()+2,segment.begin(),segment.end());return jpeg;
}
} // namespace thumbnail_fixture
