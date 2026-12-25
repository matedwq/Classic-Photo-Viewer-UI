#include <algorithm>
#include "heif_playback.hpp"
#include "avif_playback.hpp"
#include "jxl.hpp"
#include "yuv_pairs.hpp"
#include <iostream>
#include <stdexcept>
#include <vector>
#include <array>
#include <cmath>

namespace {
void check(bool v){if(!v)throw std::runtime_error("Stage 26 pixel or timing mismatch");}
// Offline-generated constant YUV planes at 4 Hz. U=120 and V=100.
void sequence(std::span<const std::uint8_t> bytes,std::initializer_list<int> lumas){
    cpv::HeifPlayback play(bytes);
    unsigned i=0;
    for(int y:lumas){
        if(i)check(play.advance());
        check(play.index()==i++&&play.delay_ms()==250);
        const auto& im=play.image();
        const double l=(y-16)/219.,u=-8./224.,v=-28./224.;
        auto code=[](double t){return int(std::round(t*255));};
        const int rgb[]={code(l+1.772*u),code(l-(.114*1.772*u+.299*1.402*v)/.587),code(l+1.402*v),255};
        for(unsigned j=0;j<im.pixels.size();++j)check(im.pixels[j]==rgb[j%4]);
    }
    check(!play.advance()||play.completed_plays()==1);
}
void rows(){
    struct P{unsigned width;std::vector<std::uint16_t> samples;};
    for(int d:{8,10,12})for(bool full:{false,true})for(bool hd:{false,true})
    for(unsigned t=0;t<4;++t)for(unsigned h=0;h<2;++h)for(unsigned w:{1u,2u,33u,38u}){
        const int m=(1<<d)-1,step=1<<(d-8);
        std::array<P,3> planes;
        for(unsigned i=0;i<3;++i){
            auto& p=planes[i];p.width=i?(w+1)/2:w;
            for(unsigned j=0;j<p.width*2;++j)p.samples.push_back(std::uint16_t((j*913+75*i+777*t)&m));
        }
        std::vector<std::uint8_t> out(4*w);
        cpv::yuv::subsampled(planes,w,0,0,1,t,h,d,full,hd,out.data());
        for(unsigned x=0;x<w;++x){
            auto chroma=[&](int c){
                auto& p=planes[c];
                int q=std::clamp(int(2*x)-int(h),0,int(4*p.width-4));
                auto tap=[&](unsigned i){return (4-int(t))*p.samples[i]+int(t)*p.samples[p.width+i];};
                return (4-q%4)*tap(q/4)+(q%4)*tap(std::min(unsigned(q/4+1),p.width-1))-8*(m+1);
            };
            const std::int64_t kr=hd?2126:2990,kb=hd?722:1140,kg=10000-kr-kb;
            const std::int64_t yr=full?m:219*step,cr=full?m:224*step;
            const auto den=yr*16*cr*10000*kg;
            const auto y=(int(planes[0].samples[x])-(full?0:16*step))*16*cr*10000*kg;
            auto code=[&](std::int64_t n){return (255*std::clamp<std::int64_t>(n,0,den)+den/2)/den;};
            auto u=chroma(1),v=chroma(2);
            check(out[x*4]==code(y+2*yr*kg*(10000-kb)*u));
            check(out[x*4+1]==code(y-2*yr*(kb*(10000-kb)*u+kr*(10000-kr)*v)));
            check(out[x*4+2]==code(y+2*yr*kg*(10000-kr)*v)&&out[x*4+3]==255);
        }
    }
}
#include "stage26_fixtures.inc"
}
int main()try{
    rows();
    sequence(fade,{80,84,88,92,96,100});
    sequence(bframes,{80,80,80,80,120,120,120,120});
    sequence(refs,{100,100,100,100,100,100,100,100});
    auto image=cpv::decode_jxl(scaled);
    check(image.width==14&&image.height==10);
    for(unsigned i=0;i<140;++i)for(unsigned c=0;c<3;++c)
        check(std::abs(int(image.pixels[4*i+2-c])-rgb[i*3+c])<=1);
    cpv::AvifPlayback player(large);
    for(int value:{96,128}){
        if(value==128)check(player.advance());
        auto& im=player.image();
        check(im.width==4096&&im.height==3200&&player.delay_ms()==500);
        for(unsigned i=0;i<im.pixels.size();++i)check(im.pixels[i]==(i%4==3?255:value));
    }
    std::cout<<"Stage 26 PASS\n";
}catch(std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
