#include "camera_raw.hpp"
#include "image_decode.hpp"
#include "scientific.hpp"
#include "thumbnail_decode.hpp"
#include "thumbnail_rows.hpp"
#include <algorithm>
#include <iostream>
#include <stdexcept>

namespace {
using namespace cpv;
using Bytes=std::vector<std::uint8_t>;
void check(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
template<class F> void reject(F run){
    try{run();}catch(const std::runtime_error&){return;}
    throw std::runtime_error("accepted invalid data");
}
void le(Bytes& b,unsigned n,unsigned len=4){
    for(unsigned i=0;i<len;++i)b.push_back(std::uint8_t(n>>(8*i)));
}
void be(Bytes& b,unsigned n,unsigned len=4){
    while(len)b.push_back(std::uint8_t(n>>(8*--len)));
}
void photo(const Bytes& b,unsigned w,unsigned h){
    bool preview=false;
    auto im=decode_for_viewer(b,preview);
    check(!preview&&im.width==w&&im.height==h,"wrong primary photo");
    for(unsigned edge:{64,128,256,512,1024}){
        auto th=decode_thumbnail(b,edge);
        check(!th.bitmap.pixels.empty()&&std::max(th.bitmap.width,th.bitmap.height)<=edge,"thumbnail");
    }
}
void pgx(){
    for(unsigned depth:{1,7,8,9,12,16,17,31,32})for(bool sign:{false,true})for(bool big:{false,true}){
        auto header=std::string("PG ")+(big?"ML ":"LM ")+(sign?"-":"+ ")+std::to_string(depth)+" 3 1\r\n";
        Bytes b(header.begin(),header.end());
        unsigned mask=UINT32_MAX>>(32-depth),step=depth<=8?1:depth<=16?2:4;
        for(auto v:{0u,mask/2,mask}){
            auto code=sign?v^(1u<<(depth-1)):v;
            if(big)be(b,code,step);else le(b,code,step);
        }
        auto im=decode_image(b);
        check(im.width==3&&im.height==1&&im.pixels[0]==0&&im.pixels[8]==255&&
              im.pixels[4]==(std::uint64_t(mask/2)*255+mask/2)/mask,"PGX sign or endian");
        b.pop_back();
        reject([&]{decode_image(b);});
    }
    Bytes b{'P','G',' ','M','L',' ','8',' ','5','1','3',' ','3','0','1','\n'};
    for(unsigned i=0;i<513*301;++i)b.push_back(std::uint8_t(i*37));
    photo(b,513,301);
}
void arri(){
    Bytes b{'A','R','R','I',18,52,86,120};
    for(unsigned n:{4096,3,60,8,6,66,1})le(b,n);
    b.resize(68);le(b,4096);le(b,72);
    b.resize(100);
    for(unsigned k=0;k<3;++k)le(b,0x3f800000);
    b.resize(120);le(b,256);
    b.resize(4096);
    for(unsigned k=0;k<24;++k)b.insert(b.end(),{0x23,0xd1,0xab});
    auto sensor=raw::unpack_camera(b);
    check(sensor.samples.size()==48&&sensor.samples[0]==0x123&&sensor.samples.back()==0xabd,"ARRI packing");
    photo(b,8,6);
    b[28]=67;
    reject([&]{camera_info(b);});
    b[28]=66;b.pop_back();
    reject([&]{camera_info(b);});
}
void sinar(){
    Bytes b{'M','M',0,42};
    be(b,8);be(b,3,2);
    auto tag=[&](unsigned id,unsigned type,unsigned count,unsigned value){
        be(b,id,2);be(b,type,2);be(b,count);be(b,value);
    };
    tag(271,2,9,240);tag(272,2,10,249);tag(50453,2,1,0);be(b,50);
    be(b,11,2);
    for(auto pair:std::array<std::pair<unsigned,unsigned>,7>{{{256,8},{257,6},{258,16},{259,1},{262,32803},{277,1},{322,8}}})
        tag(pair.first,3,1,pair.second<<16);
    tag(323,3,1,6u<<16);tag(324,4,1,260);tag(325,4,1,96);
    tag(33422,1,4,0x01000201);be(b,0);
    b.resize(240);
    const char name[]="Sinar AG\0Sinarback";
    b.insert(b.end(),name,name+sizeof(name));
    b.resize(260);
    for(unsigned i=0;i<48;++i)be(b,500+i,2);
    auto sensor=raw::unpack_camera(b);
    check(sensor.samples.size()==48&&sensor.samples[0]==500&&sensor.samples.back()==547,"Sinar samples");
    photo(b,8,6);
    b.pop_back();reject([&]{camera_info(b);});
}
void casio(){
    Bytes b{7,32,77,77,0,2,0,1};
    be(b,23);b.resize(22);be(b,3,2);
    be(b,136+1350+300);b.resize(38+11);
    std::string name="QV-10 series";
    b.insert(b.end(),name.begin(),name.end());
    for(unsigned v:{3,1350,150,150})be(b,v,2);
    b.insert(b.end(),128,1);
    // 1800 constant Y blocks and 300 blocks per chroma plane.
    for(int i=0;i<450;++i)b.insert(b.end(),{0x28,0xa2,0x8a});
    b.insert(b.end(),300,0);
    photo(b,480,240);
    check(decode_image(b).pixels.front()==128,"Casio scan reconstruction");
    b[26]^=1;
    reject([&]{decode_image(b);});
}
void medical(){
    Bytes b;
    auto element=[&](unsigned group,unsigned key,Bytes value){
        le(b,group,2);le(b,key,2);le(b,unsigned(value.size()));b.insert(b.end(),value.begin(),value.end());
    };
    auto header=[&](std::string code){
        element(8,0,{20,0,0,0});element(8,16,Bytes(code.begin(),code.end()));
        element(40,16,{2,0});element(40,17,{3,0});
    };
    header("ACR-NEMA 1.0");
    element(40,256,{12,0});element(40,257,{12,0});
    element(32736,16,{0,240,255,1,32,0,0,240,255});
    photo(b,3,2);
    auto im=decode_image(b);
    check(im.pixels.front()==0&&im.pixels[4]==255,"12-bit ACR");
    b.pop_back();reject([&]{decode_image(b);});
    b.clear();header("ACRNEMA_LIBIDO_1.1");
    element(40,18,{2,0});element(40,256,{8,0});
    element(32736,16,{0,1,2,3,4,5,6,7,8,9,10,11});
    auto planes=science::parse(SceneBytes(b));
    check(planes.pages==2&&planes.info.width==2&&planes.info.height==3&&
          planes.draw(1,0).pixels.front()==6,"LibIDO volume");
    reject([&]{planes.draw(2,0);});
}
template<unsigned step> void fractional(){
    constexpr unsigned w=1031,h=1023,stride=step*w+3;
    Bytes data(stride*h,255);
    for(unsigned i=0;i<data.size();i+=11)data[i]=std::uint8_t(i*97);
    for(unsigned edge:{5,8,129,256}){
        auto run=[&](bool scalar){
            ScopedDecodePolicy policy({scalar,scalar});
            ThumbnailRows rows(w,h,edge,{},{},true);
            for(unsigned y=0;y<h;y+=499)
                rows.batch<step,false>(std::span(data).subspan(y*stride),stride,std::min(499u,h-y));
            return rows.finish();
        };
        auto ref=run(true),fast=run(false);
        check(ref.pixels==fast.pixels,"fractional thumbnail");
    }
}
}
int main()try{
    pgx();arri();sinar();casio();medical();fractional<3>();fractional<4>();
    std::cout<<"Stage 32 PASS\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
