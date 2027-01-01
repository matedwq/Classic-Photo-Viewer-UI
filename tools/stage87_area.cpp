// Same-process workers with balanced AB/BA scheduling in stage70_interleave.
// No disk I/O, fixture construction or result digest in the measured interval.
#include "thumbnail_core.hpp"
#include <chrono>
#include <iostream>
#include <span>
namespace {
std::uint64_t digest(std::span<const std::uint8_t> values){
    std::uint64_t h=1;
    for(auto v:values)h=h*131+v;
    return h;
}
}
int main()try{
    using namespace cpv;
    unsigned key,task;
    while(std::cin>>key>>task){
        if(task!=87||key>3)return 2;
        unsigned w=key<2?1602:1501,h=key<2?1002:999,edge=key<2?801:961;
        Image image{w,h,{}};
        image.pixels.resize(4ull*w*h);
        unsigned s=1234567;
        for(size_t i=0;i<image.pixels.size();i+=4){
            s=s*1664525+1013904223;
            for(unsigned c=0;c<4;++c)image.pixels[i+c]=std::uint8_t(s>>(c*8));
            if(!(key&1))image.pixels[i+3]=255;
        }
        ThumbnailLimits limits;
        std::cout<<image.pixels.size()<<' '<<digest(image.pixels)<<std::endl;
        unsigned run;
        while(std::cin>>run&&run){
            auto start=std::chrono::steady_clock::now();
            auto out=make_thumbnail(image,edge,1,limits);
            auto elapsed=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
            if(out.width!=edge||out.has_alpha!=bool(key&1))return 3;
            std::cout<<digest(out.pixels)<<' '<<elapsed<<std::endl;
        }
    }
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
