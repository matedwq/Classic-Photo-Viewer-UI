// Offline JPEG XR test. Pass the Skia CMYK yellow JPEG on manifest line
// 1261 to exercise the same physical ink table through another container.
#include "../tests/stage40_patterns.hpp"
#include "jxr.hpp"
#include "heif_icc.hpp"
#include <fstream>
#include <iostream>
using namespace cpv;
using namespace patterns;
// Single 16x16 DC-only tile. The zero coefficients represent the midpoint
// of the full source range. The directory includes an ICC tag.
Bytes xr(unsigned fmt, const Bytes& profile){
    Bytes stream{'W','M','P','H','O','T','O',0,17,0,0xc0,std::uint8_t(fmt),0,15,0,15};
    stream.push_back(fmt<16?3:131);
    if((fmt&15)==2)stream.push_back(0);
    stream.insert(stream.end(),{128,0,255,0,0,1,0});
    stream.resize(stream.size()+8);
    Bytes b{'I','I',188,1,8,0,0,0,5,0};
    auto le=[&](unsigned v,unsigned count){for(unsigned i=0;i<count;++i)b.push_back(std::uint8_t(v>>(8*i)));};
    auto tag=[&](unsigned id,unsigned type,unsigned count,unsigned v){le(id,2);le(type,2);le(count,4);le(v,4);};
    tag(0x8773,7,unsigned(profile.size()),74+unsigned(stream.size()));
    tag(0xbc80,4,1,16);tag(0xbc81,4,1,16);tag(0xbcc0,4,1,74);tag(0xbcc1,4,1,unsigned(stream.size()));le(0,4);
    b.insert(b.end(),stream.begin(),stream.end());b.insert(b.end(),profile.begin(),profile.end());return b;
}
int main(int argc,char** argv)try{
    check(argc==2,"expected a profiled CMYK JPEG");
    std::ifstream file(argv[1],std::ios::binary|std::ios::ate);
    check(file&&file.tellg()>0&&file.tellg()<=(8<<20),"file size");
    Bytes source(static_cast<std::size_t>(file.tellg()));
    file.seekg(0);
    check(bool(file.read(reinterpret_cast<char*>(source.data()),source.size())),"input");
    auto printer=jpeg_profile(source);
    auto ink=read_cmyk_icc(printer);
    check(bool(ink),"missing ink transform");
    Bytes gray(160);
    set(gray,0,160);gray[8]=4;set(gray,12,0x6d6e7472);set(gray,16,0x47524159);
    set(gray,20,0x58595a20);set(gray,36,0x61637370);set(gray,128,1);set(gray,132,0x6b545243);
    set(gray,136,144);set(gray,140,14);set(gray,144,0x63757276);set(gray,152,1);gray[156]=1;
    for(unsigned code:{1,2,0x51,0x52}){
        const auto& p=code>16?printer:gray;
        auto b=xr(code,p);Image im;read_jxr(b,&im);
        Bytes expected{188,188,188,255};
        double v=(code&15)==1?128./255:32768./65535;
        if(code>16)ink.store(expected.data(),v,v,v,v);
        check(im.width==16&&im.height==16&&im.pixels.size()==1024,"dimensions");
        for(size_t i=0;i<im.pixels.size();++i)check(im.pixels[i]==expected[i%4],"DC output mismatch");
    }
    std::cout<<"JPEG XR GRAY and CMYKDIRECT 8 and 16 bit profiles passed\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
