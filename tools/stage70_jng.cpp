// Development probe. Constant neutral 12-bit DCT blocks have no AC and
// zero DC, so every decoded sample must have the same mid-range value.
// Exercise partial MCUs, progressive scans, fragmented JDAT and alpha.
#include "deflate.hpp"
#include "scene.hpp"
#include "thumbnail_test_fixtures.hpp"
#include <iostream>
using namespace thumbnail_fixture;
namespace {
Bytes grey(unsigned w,unsigned h,unsigned n,bool progressive){
    Bytes b{255,216},q(65,1);
    q[0]=0;
    marker(b,0xdb,q);
    Bytes f{12,0,uint8_t(h),0,uint8_t(w),uint8_t(n)};
    for(unsigned k=1;k<=n;++k)f.insert(f.end(),{uint8_t(k),17,0});
    marker(b,progressive?0xc2:0xc1,f);
    Bytes tables(36);tables[1]=tables[19]=1;tables[18]=16;
    marker(b,0xc4,tables);
    auto scan=[&](unsigned component){
        Bytes header{uint8_t(component?1:n)};
        for(unsigned k=1;k<=n;++k)
            if(!component||k==component)header.insert(header.end(),{uint8_t(k),0});
        header.insert(header.end(),{uint8_t(component?1:0),uint8_t(progressive&&!component?0:63),0});
        marker(b,0xda,header);
        auto bits=((w+7)/8)*((h+7)/8)*(component?1:n)*(progressive?1:2);
        b.insert(b.end(),bits/8,0);
        if(bits%8)b.push_back(uint8_t((1u<<(8-bits%8))-1));
    };
    scan(0);
    if(progressive)for(unsigned k=1;k<=n;++k)scan(k);
    b.insert(b.end(),{255,217});
    return b;
}
}
int main()try{
    unsigned count=0;
    for(unsigned w:{1,7,8,9,15,16,17,31})
    for(unsigned h:{1,8,13,19})
    for(unsigned n:{1,3})
    for(bool alpha:{false,true})
    for(bool progressive:{false,true}){
        Bytes b{139,74,78,71,13,10,26,10},hdr;
        be(hdr,w);be(hdr,h);
        hdr.insert(hdr.end(),{uint8_t(7+n+4*alpha),12,8,uint8_t(progressive?8:0),uint8_t(alpha?8:0),0,0,0});
        chunk(b,"JHDR",hdr);
        auto raw=grey(w,h,n,progressive);
        auto pos=1+((w*17+h*23)%(raw.size()-1));
        chunk(b,"JDAT",Bytes(raw.begin(),raw.begin()+pos));
        if(alpha){
            Bytes a(h*(w+1),91);
            for(unsigned i=0;i<h;++i)a[(w+1)*i]=0;
            chunk(b,"IDAT",cpv::deflate::encode_zlib(a));
        }
        chunk(b,"JDAT",Bytes(raw.begin()+pos,raw.end()));
        chunk(b,"IEND",{});
        auto scene=cpv::parse_scene(b);
        for(unsigned edge:{0,1,2,4,8,13,32}){
            auto im=scene.draw(0,edge);
            unsigned d=1;
            if(edge&&!alpha)while(d<8&&std::max(w,h)/d>=2*edge)d*=2;
            if(im.width!=(w+d-1)/d||im.height!=(h+d-1)/d||im.pixels.size()!=im.width*im.height*4)return 1;
            for(size_t i=0;i<im.pixels.size();++i)
                if(im.pixels[i]!=(i%4==3?(alpha?91:255):128))return 2;
            ++count;
        }
    }
    std::cout<<count<<" native JNG raster comparisons passed\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 3;}
