#include "raw.hpp"
#include "decode_policy.hpp"
#include "dng.hpp"
#include "thumbnail_decode.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <source_location>
#include <stdexcept>
#include <string>

namespace {
using namespace cpv;
using Buffer=std::vector<std::uint8_t>;
void check(bool ok,std::source_location at=std::source_location::current()){
    if(!ok)throw std::runtime_error("RAW colour test line "+std::to_string(at.line()));
}
template<class F> void reject(F f){
    try{f();}catch(const std::runtime_error&){return;}
    check(false);
}
constexpr char pattern[]="110112112110201021112110110112021201";
constexpr unsigned bayer[]{0,1,1,2};
unsigned channel(unsigned x,unsigned y,bool fuji){
    return fuji?unsigned(pattern[x%6+6*(y%6)]-'0'):bayer[x%2+2*(y%2)];
}
// A flat but strongly coloured field. A single wrong phase in any repair
// immediately changes the expected 16-bit sample.
Buffer fixture(bool fuji,unsigned bad=0,bool match=true){
    constexpr unsigned fields=19,top=14+12*fields,xy=top+36,colour=xy+16,
                       calibration=colour+72,op=calibration+72,pixels=op+64,w=48,h=36;
    Buffer data;
    auto put=[&](unsigned v,unsigned n=4){
        for(unsigned i=0;i<n;++i)data.push_back(std::uint8_t(v>>(8*i)));
    };
    auto be=[&](unsigned v){
        for(int i=3;i>=0;--i)data.push_back(std::uint8_t(v>>(8*i)));
    };
    auto field=[&](unsigned id,unsigned value,unsigned type=4,unsigned count=1){
        put(id,2);put(type,2);put(count);put(value);
    };
    put(0x2a4949);put(8);put(fields,2);
    field(256,w);field(257,h);field(258,16,3);field(259,1,3);field(262,32803,3);
    field(273,pixels);field(277,1,3);field(278,h);field(279,2*w*h);
    field(33421,fuji?0x60006:0x20002,3,2);
    field(33422,fuji?top:0x02010100,1,fuji?36:4);
    field(50706,0x401,1,4);field(50721,colour,10,9);field(50723,calibration,10,9);
    field(50729,xy,5,2);field(50931,65,1,2);field(50932,match?65:66,1,2);
    field(51008,op,7,bad==4?28:64);field(51109,pixels+2*w*h,10);
    put(0);check(data.size()==top);
    for(unsigned i=0;i<36;++i)put(pattern[i]-'0',1);
    put(3);put(10);put(bad==3?8:4);put(10);
    for(unsigned m=0;m<2;++m)for(unsigned i=0;i<9;++i){
        put(i%4?0:m&&i==0?2:1);put(1);
    }
    check(data.size()==op);
    be(1);be(bad==4?4:5);be(0x01030000);be(bad==5?1:0);
    if(bad==4){
        be(8);be(0);be(0);data.resize(pixels);
    }else{
        be(44);be(0);be(2);be(1);
        be(0);be(bad==1?w:0);be(14);be(12);
        be(12);be(10);be(bad==2?h+1:17);be(16);
    }
    check(data.size()==pixels);
    for(unsigned y=0;y<h;++y)for(unsigned x=0;x<w;++x){
        const bool defect=(!x&&!y)||(x>=10&&x<16&&y>=12&&y<17);
        put(defect?0:10000+13000*channel(x,y,fuji),2);
    }
    put(1);put(2);
    return data;
}
void tags(){
    for(bool fuji:{false,true}){
        for(unsigned mode:{0u,4u,5u}){
            auto b=fixture(fuji,mode);
            auto s=raw::unpack_dng(b);
            check(s.xtrans==fuji&&s.camera.exposure==.5);
            check(std::abs(s.camera.neutral[0]-1)<1e-10);
            check(std::abs(s.camera.neutral[1]-2./3)<1e-10);
            check(std::abs(s.camera.neutral[2]-.5)<1e-10);
            for(unsigned y=0;y<36;++y)for(unsigned x=0;x<48;++x)
                check(s.samples[48*y+x]==10000+13000*channel(x,y,fuji));
            auto full=decode_dng(b);
            check(full.width==48&&full.height==36);
            auto thumb=decode_thumbnail(b,16);
            check(thumb.bitmap.width==16&&thumb.bitmap.height==12);
        }
        auto s=raw::unpack_dng(fixture(fuji,0,false));
        check(std::abs(s.camera.neutral[0]-.75)<1e-10&&s.camera.neutral[1]==1);
        for(unsigned i=1;i<=3;++i)reject([&]{raw::unpack_dng(fixture(fuji,i));});
    }
    raw::Camera c;
    c.matrix=true;c.illuminant[0]=2856;c.illuminant[1]=6504;
    c.color[0][0]=.5;c.color[1][0]=.75;
    c.analog={.7,1,.6};
    raw::set_white_xy(c,.3127,.3290);
    check(std::abs(c.neutral[0]-.75*.7*.3127/.3290)<.001);
}
void highlights(){
    raw::Sensor s;
    s.width=s.height=s.right=s.bottom=s.w=s.h=24;
    s.channels=1;s.depth=16;s.white.fill(65535);s.black={0};
    s.bayer=s.directional=s.balance_edges=true;
    s.pattern={0,1,1,2};s.samples.resize(576);
    auto& cam=s.camera;
    cam.analog=cam.neutral={.5,1,.75};
    cam.exposure=-1;cam.has_forward=cam.matrix=true;
    cam.forward[0]=cam.forward[1]={.436075,.385065,.143060,.222505,.716879,.060616,.013932,.097105,.713863};
    auto set=[&](raw::Triple values){
        for(unsigned i=0;i<576;++i)
            s.samples[i]=std::uint16_t(std::lround(65535*values[channel(i%24,i/24,false)]));
    };
    set({.6,1,.9});
    for(auto& image:{raw::render(s),raw::render_dng_thumbnail(s,6),raw::render_bayer_thumbnail(s,6)})
        for(unsigned i=0;i<image.width*image.height;++i)
            for(unsigned c=0;c<3;++c)check(std::abs(int(image.pixels[4*i+c])-203)<=1);
    for(auto value:{raw::Triple{.3,1,.92},raw::Triple{1,1,.8},raw::Triple{.3,.6,.45}}){
        set(value);
        auto a=raw::render(s);
        const auto& p=a.pixels;
        const auto expected=255*(1.055*std::pow(value[1]*.5,1/2.4)-.055);
        check(std::abs(p[1]-expected)<1.5);
    }
}
void vector_rows(){
    // Compare every output byte including the borders, tails, orientation,
    // black subtraction, clipping fallback and phase changes at odd crops.
    unsigned random=46917;
    for(unsigned phase=0;phase<4;++phase)for(unsigned o=1;o<=8;++o)
        for(unsigned width=8;width<=37;++width){
            raw::Sensor s;
            s.x=width%3;s.y=(width/3)%3;
            s.w=width;s.h=19;s.orientation=o;
            s.width=s.right=s.w+s.x+width%2;
            s.height=s.bottom=s.h+s.y+(width/3)%2;
            s.bayer=s.directional=s.balance_edges=true;
            s.depth=10+width%7;s.white.fill((1u<<s.depth)-1);
            s.channels=1;s.black={16};
            s.camera.matrix=true;
            s.camera.neutral={.58,1,.72};
            s.camera.color[0]={.8,-.12,.06,-.03,1.2,.1,.05,.01,.9};
            for(unsigned i=0;i<4;++i)s.pattern[i]=bayer[i^phase];
            s.samples.resize(s.width*s.height);
            for(auto& sample:s.samples){
                random=random*1664525u+1013904223u;
                sample=std::uint16_t(random>>(32-s.depth));
                if(width%5==0&&random%13==0)sample=std::uint16_t(s.white[0]);
            }
            for(unsigned i=0;i<width;i+=11)s.samples[s.width*4+i]=std::uint16_t(s.white[0]);
            auto accelerated=raw::render(s);
            ScopedDecodePolicy scalar({true,true});
            auto reference=raw::render(s);
            check(accelerated.width==reference.width&&accelerated.height==reference.height);
            check(accelerated.pixels==reference.pixels);
        }
}
void edges(){
    for(bool fuji:{false,true})for(unsigned phase=0;phase<(fuji?36u:4u);++phase){
        raw::Sensor s;
        s.width=s.w=s.right=36;s.height=s.h=s.bottom=24;
        s.bayer=s.directional=s.balance_edges=true;
        s.xtrans=fuji;s.channels=1;s.black={0};s.samples.resize(36*24);
        for(unsigned i=0;i<4;++i)s.pattern[i]=bayer[i^(phase%4)];
        for(unsigned i=0;i<36;++i)s.mosaic6[i]=channel(i%6+phase%6,i/6+phase/6,true);
        for(unsigned bits=10;bits<=16;++bits)for(unsigned axis=0;axis<2;++axis){
            s.depth=bits;s.white.fill((1u<<bits)-1);
            for(unsigned i=0;i<s.samples.size();++i){
                const bool dark=axis?i/36<12:i%36<18;
                s.samples[i]=std::uint16_t(std::lround(s.white[0]*(dark?.08:.64)));
            }
            auto im=raw::render(s);unsigned error=0;
            for(unsigned y=2;y<22;++y)for(unsigned x=2;x<34;++x){
                unsigned i=y*36+x;
                auto v=s.samples[i]/s.white[0];
                int code=int(std::lround(255*(1.055*std::pow(v,1/2.4)-.055)));
                unsigned k=fuji?s.mosaic6[x%6+6*(y%6)]:s.pattern[x%2+2*(y%2)];
                check(std::abs(int(im.pixels[4*i+2-k])-code)<=1);
                for(unsigned c=0;c<3;++c)error+=std::abs(int(im.pixels[4*i+c])-code);
            }
            check(error<=(fuji?7000u:1920u));
        }
    }
}
}
int main(){
    try{tags();highlights();edges();vector_rows();}
    catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
    return 0;
}
