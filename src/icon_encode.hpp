// Build tool only. Write a multi-image ICO with independently compressed
// 32-bit RGBA frames. Verify every frame using the native PNG decoder.
#pragma once
#include "deflate.hpp"
#include "png.hpp"
#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <stdexcept>

namespace cpv::icon_file {
using Bytes=cpv::deflate::Bytes;
using Byte=std::uint8_t;
inline void require(bool ok) {
    if(!ok) throw std::runtime_error("icon encoding or verification failed");
}
inline void big(Bytes& out,unsigned n) {
    for(int k:{24,16,8,0}) out.push_back(Byte(n>>k));
}
inline void little(Bytes& out,unsigned n,int count) {
    for(int k=0;k<count;++k) out.push_back(Byte(n>>(8*k)));
}
inline void chunk(Bytes& out,const char* name,const Bytes& data) {
    big(out,unsigned(data.size()));
    const auto start=out.size();
    out.insert(out.end(),name,name+4);
    out.insert(out.end(),data.begin(),data.end());
    unsigned crc=~0u;
    for(auto i=start;i<out.size();++i) {
        crc^=out[i];
        for(int bit=0;bit<8;++bit) crc=(crc>>1)^((crc&1)?0xedb88320u:0u);
    }
    big(out,~crc);
}
inline int paeth(int a,int b,int c) {
    const int x=std::abs(b-c),y=std::abs(a-c),z=std::abs(a+b-2*c);
    return x<=y && x<=z?a:y<=z?b:c;
}
inline Bytes png(const cpv::Image& im) {
    require(im.width && im.height && im.width<=2048 && im.height<=512);
    const unsigned stride=4*im.width;
    require(im.pixels.size()==stride*im.height);
    Bytes rows,cur(stride),above(stride),best(stride+1),trial(stride+1);
    for(unsigned y=0;y<im.height;++y) {
        std::copy_n(im.pixels.data()+stride*y,stride,cur.begin());
        for(unsigned i=0;i<stride;i+=4) std::swap(cur[i],cur[i+2]);
        int low=1<<30;
        for(int mode:{0,1,2,3,4}) {
            int score=0;
            trial[0]=Byte(mode);
            for(unsigned i=0;i<stride;++i) {
                int a=i<4?0:cur[i-4],b=above[i],c=i<4?0:above[i-4];
                int pred=mode==0?0:mode==1?a:mode==2?b:mode==3?(a+b)/2:paeth(a,b,c);
                int d=Byte(cur[i]-pred);
                trial[i+1]=Byte(d);
                score+=std::min(d,256-d);
            }
            if(score<low) {low=score;best=trial;}
        }
        rows.insert(rows.end(),best.begin(),best.end());
        cur.swap(above);
    }
    Bytes data{137,80,78,71,13,10,26,10},ihdr;
    big(ihdr,im.width); big(ihdr,im.height);
    ihdr.insert(ihdr.end(),{8,6,0,0,0});
    chunk(data,"IHDR",ihdr);
    chunk(data,"IDAT",cpv::deflate::encode_zlib(rows,128));
    chunk(data,"IEND",{});
    const auto round=cpv::decode_png(data);
    require(round.width==im.width && round.height==im.height && round.pixels==im.pixels);
    return data;
}
inline std::size_t writeIco(const std::filesystem::path& file,const std::map<int,Bytes>& images) {
    require(!images.empty() && images.size()<=256);
    Bytes data;
    little(data,0,2); little(data,1,2); little(data,unsigned(images.size()),2);
    unsigned offset=6+unsigned(images.size())*16;
    for(const auto& [n,bytes]:images) {
        require(n>=16 && n<=256 && !bytes.empty() && bytes.size()<=0xffffffffu-offset);
        data.insert(data.end(),{Byte(n),Byte(n),0,0});
        little(data,1,2); little(data,32,2);
        little(data,unsigned(bytes.size()),4); little(data,offset,4);
        offset+=unsigned(bytes.size());
    }
    for(const auto& kv:images) data.insert(data.end(),kv.second.begin(),kv.second.end());
    require(data.size()==offset);
    std::ofstream out(file,std::ios::binary);
    out.write(reinterpret_cast<const char*>(data.data()),std::streamsize(data.size()));
    out.close(); require(bool(out));
    return data.size();
}
}
