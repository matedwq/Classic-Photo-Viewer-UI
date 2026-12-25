// Offline comparison. Both revisions render exactly the same generated
// linear sensor rasters. No file reads or generation in the timed interval.
#include <string_view>
#include <cstdlib>
#include "raw.hpp"
#include <algorithm>
#include <chrono>
#include <iostream>

int main(){
    using namespace cpv;
    constexpr unsigned w=2048,h=1536;
    for(std::string_view name:{"Bayer","Portrait","X-Trans","Foveon","Quattro"}){
        raw::Sensor s;
        s.width=s.w=s.right=w;s.height=s.h=s.bottom=h;
        s.depth=12;s.white.fill(4095);
        s.stacked_rgb=name=="Foveon"||name=="Quattro";
        s.subsampled_rg=name=="Quattro";
        s.orientation=name=="Portrait"?6:1;
        s.channels=s.stacked_rgb?3:1;
        s.black.assign(s.channels,0);
        s.bayer=!s.stacked_rgb;s.directional=true;
        s.xtrans=name=="X-Trans";
        s.pattern={0,1,1,2};
        for(unsigned i=0;i<36;++i)s.mosaic6[i]="110112112110201021112110110112021201"[i]-'0';
        s.samples.resize(w*h*s.channels);
        for(unsigned y=0;y<h;++y)for(unsigned x=0;x<w;++x){
            // A high contrast chart and a textured gradient, with a
            // different response in each channel in the lower half.
            const unsigned base=y<h/2?(((x/32+y/64)&1)?3000:240):200+(x+y)%2700+((x*y)%61);
            auto level=[&](unsigned c){return std::uint16_t(y<h/2?base:base*(4+c)/6);};
            const auto i=y*w+x;
            if(s.bayer)s.samples[i]=level(s.xtrans?s.mosaic6[y%6*6+x%6]:s.pattern[y%2*2+x%2]);
            else for(unsigned c=0;c<3;++c)
                if(!s.subsampled_rg||c==2||!((x|y)&1))s.samples[3*i+c]=level(c);
        }
        auto first=raw::render(s);
        std::array<long long,5> times{};
        for(auto& us:times){
            const auto start=std::chrono::steady_clock::now();
            auto next=raw::render(s);
            us=std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now()-start).count();
            if(first.pixels!=next.pixels||!us)return 1;
        }
        std::sort(times.begin(),times.end());
        unsigned long long error=0;
        if(s.orientation==1){
            // Compare green to a reference interior site of the same
            // patch, excluding intersections, borders and the gradient.
            for(unsigned y=4;y<h/2-4;++y)if(y%64>=4&&y%64<60)
                for(unsigned x=4;x<w-4;++x){
                    const auto row=first.pixels.data()+4*w*y;
                    error+=std::abs(int(row[4*x+1])-int(row[4*(x/32*32+16)+1]));
                }
        }
        std::cout<<name<<" "<<times[2]<<" "<<error<<"\n";
    }
}
