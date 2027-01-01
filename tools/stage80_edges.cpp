// Original analytic scenes. Compile the same file against either core.
#include "raw.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <stdexcept>

namespace {
using namespace cpv;
constexpr char pattern[]="110112112110201021112110110112021201";

raw::Sensor scene(bool fuji,unsigned phase,unsigned bits,unsigned width,unsigned height){
    raw::Sensor s;
    s.width=s.right=s.w=width;s.height=s.bottom=s.h=height;
    s.channels=1;s.depth=bits;s.black={0};s.white.fill((1u<<bits)-1);
    s.xtrans=fuji;s.bayer=s.directional=s.balance_edges=true;
    for(unsigned i=0;i<36;++i)
        s.mosaic6[i]=pattern[(i%6+phase%6)%6+6*((i/6+phase/6)%6)]-'0';
    constexpr unsigned bayer[]={0,1,1,2};
    for(unsigned i=0;i<4;++i)s.pattern[i]=bayer[i^phase%4];
    s.samples.resize(width*height);
    return s;
}
double level(unsigned axis,unsigned x,unsigned y,unsigned w,unsigned h){
    if(axis==0)return x<w/2?.08:.64;
    if(axis==1)return y<h/2?.08:.64;
    if(axis==2)return .08+.56*(x+y)/(w+h);
    if(axis==3)return x*h<y*w?.08:.64;
    return .4+.16*std::sin(x*.11)+.17*std::cos(y*.09)+.03*std::sin(.75*(x+y));
}
void fill(raw::Sensor& s,unsigned axis){
    for(unsigned y=0;y<s.h;++y)for(unsigned x=0;x<s.w;++x)
        s.samples[x+s.w*y]=std::uint16_t(std::lround(s.white[0]*level(axis,x,y,s.w,s.h)));
}
void measure(bool fuji){
    const char* label=fuji?"X-Trans":"Bayer";
    for(unsigned axis=0;axis<5;++axis){
        long long error=0;
        for(unsigned p=0;p<(fuji?36u:4u);++p)for(unsigned b=10;b<=16;++b){
            auto s=scene(fuji,p,b,48,36);
            fill(s,axis);
            auto im=raw::render(s);
            for(unsigned y=2;y<s.h-2;++y)for(unsigned x=2;x<s.w-2;++x){
                auto i=x+y*s.w;
                const double v=s.samples[i]/s.white[0];
                const int code=int(std::lround(255*(1.055*std::pow(v,1/2.4)-.055)));
                const unsigned k=fuji?s.mosaic6[x%6+6*(y%6)]:s.pattern[x%2+2*(y%2)];
                if(std::abs(code-im.pixels[4*i+2-k])>1)throw std::runtime_error("measured site changed");
                for(unsigned c=0;c<3;++c){
                    int delta=code-im.pixels[4*i+c];
                    error+=delta*delta;
                }
            }
        }
        std::printf("%s scene %u squared error %lld\n",label,axis,error);
    }
    for(unsigned axis:{2u,4u}){
        auto s=scene(fuji,0,14,2048,1536);
        fill(s,axis);
        unsigned sum=0;
        for(unsigned i=0;i<6;++i){
            auto t=std::chrono::steady_clock::now();
            auto image=raw::render(s);
            auto dt=std::chrono::steady_clock::now()-t;
            sum+=image.pixels.at(10000);
            if(i)std::printf("%s scene %u us %lld\n",label,axis,
                static_cast<long long>(std::chrono::duration_cast<std::chrono::microseconds>(dt).count()));
        }
        if(!sum)throw std::runtime_error("empty output");
    }
}
}
int main(){measure(false);measure(true);}
