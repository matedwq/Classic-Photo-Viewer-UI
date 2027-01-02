// Build in the development tree against cpv_codec with src and tests on the include path.
// Each 8 x 8 map block has a known constant value. The 16 x 16 grid
// covers every 8-bit code, so no JPEG encoder or reference decoder is needed.
#include "decode_policy.hpp"
#include "professional.hpp"
#include "stage40_patterns.hpp"
#include <algorithm>
#include <array>
#include <cstdio>
#include <iostream>

namespace {
using namespace patterns;
using namespace cpv;
Bytes map(bool iso,unsigned side){
    Bytes meta;
    if(iso){
        append(meta,"urn:iso:std:iso:ts:21496:-1");
        meta.push_back(0);
        put(meta,0);
        meta.push_back(64);
        for(int n:{0,3,-1,3,2}){put(meta,unsigned(n));put(meta,1);}
        for(int n:{0,1}){put(meta,1);put(meta,64);}
    }else{
        append(meta,"http://ns.adobe.com/xap/1.0/");
        meta.push_back(0);
        append(meta,"<rdf:Description xmlns:x='http://ns.adobe.com/hdr-gain-map/1.0/' "
                    "x:GainMapMin='-1' x:GainMapMax='3' x:Gamma='2' x:HDRCapacityMax='3'/>");
    }
    auto data=mpf(meta,iso?226:225,0,side);
    auto start=10+(unsigned(data[57])<<16)+(unsigned(data[58])<<8)+data[59];
    data.resize(start+2+4+meta.size());
    Bytes q(65,8);
    q[0]=0;
    marker(data,219,q);
    marker(data,192,{8,0,128,0,128,1,1,17,0});
    Bytes tables(17);
    tables[4]=9;
    for(int i=0;i<=8;++i)tables.push_back(std::uint8_t(i));
    tables.push_back(16);tables.push_back(1);tables.resize(tables.size()+16);
    marker(data,196,tables);
    marker(data,218,{1,1,0,0,63,0});
    // DC difference -128 at the first block, then +1 throughout.
    unsigned pending=0,bits=0;
    auto write=[&](unsigned value,unsigned count){
        pending=(pending<<count)|value;
        bits+=count;
        while(bits>=8){
            bits-=8;
            data.push_back(std::uint8_t(pending>>bits));
            if(data.back()==255)data.push_back(0);
        }
    };
    write(8,4);write(127,8);write(0,1);
    for(unsigned i=1;i<256;++i)write(6,6);
    if(bits)write((1u<<(8-bits))-1,8-bits);
    put(data,0xffd9,2);
    set(data,52,unsigned(data.size()-start));
    return data;
}

double expected(unsigned x,unsigned y,unsigned size,double headroom){
    // Independent pixel-centre mapping from the base grid to the gain map.
    auto coord=[&](unsigned p){
        double t=std::clamp((p+.5)*128/size-.5,0.,127.);
        unsigned a=unsigned(t);
        return ((1-(t-a))*(a/8)+(t-a)*(std::min(127u,a+1)/8));
    };
    double code=coord(x)+16*coord(y);
    double stops=std::clamp(std::log2(headroom),0.,3.);
    double scale=std::pow(2.,(-1+4*std::sqrt(code/255.))*stops/3);
    double base=std::pow((128/255.+.055)/1.055,2.4);
    return (base+1./64)*scale-1./64;
}
}

int main()try{
    std::puts("metadata,image_side,map_side,headroom,pixels,max_linear_error");
    for(bool iso:{false,true})for(auto size:{128u,256u}){
        auto data=map(iso,size);
        auto sdr=decode_hdr(data,{});
        check(sdr.width==size&&sdr.height==size,"SDR dimensions");
        for(unsigned i=0;i<sdr.pixels.size();++i)
            check(sdr.pixels[i]==(i%4==3?255:128),"SDR fallback");
        for(float h:{1.f,1.5f,2.f,4.f,8.f,16.f}){
            std::vector<float> a,b;
            auto image=decode_hdr(data,{0,1,true,&a,h});
            ScopedDecodePolicy policy({true,true});
            auto scalar=decode_hdr(data,{0,1,true,&b,h});
            check(a.size()==size*size*4&&a==b&&image.pixels==scalar.pixels,"scalar comparison");
            double maximum=0;
            for(unsigned y=0;y<size;++y)for(unsigned x=0;x<size;++x){
                double value=expected(x,y,size,h);
                unsigned i=4*(y*size+x);
                for(unsigned c=0;c<3;++c){
                    double error=std::abs(a[i+c]-value);
                    check(std::isfinite(error),"non-finite result");
                    maximum=std::max(maximum,error);
                }
                check(a[i+3]==1,"opacity");
            }
            std::printf("%s,%u,128,%g,%u,%.9g\n",iso?"ISO 21496-1":"XMP",size,h,size*size,maximum);
            check(maximum<2.e-6,"linear precision");
        }
    }
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
