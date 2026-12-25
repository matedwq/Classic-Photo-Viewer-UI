// Isolate the animation canvas -> Core Graphics handoff. Build once per
// revision with its own sources. Pixel comparison is outside the timer.
#include "cocoa.hpp"
#include "bmp.hpp"
#include "pixel_ops.hpp"
#include <algorithm>
#include <chrono>
#include <iostream>
#include <cstring>

using namespace cpv;
using namespace cpv::mac;

static Picture present(const Image& frame){
#ifdef CPV_PREVIOUS
    Image im=frame;
    if(has_transparency(im))
        pixel_ops::convert(im.pixels.data(),im.pixels.data(),im.pixels.size()/4,pixel_ops::Op::premultiply);
    return picture(im.width,im.height,std::move(im.pixels));
#else
    auto buffer=std::make_unique_for_overwrite<std::uint8_t[]>(frame.pixels.size());
    auto* dst=buffer.get();
    pixel_ops::convert(frame.pixels.data(),dst,frame.pixels.size()/4,pixel_ops::Op::premultiply);
    return make_picture(frame.width,frame.height,std::move(buffer),dst,frame.pixels.size());
#endif
}

int main(){
    using Clock=std::chrono::steady_clock;
    for(unsigned width:{800u,1920u,3840u})for(unsigned mode:{0u,1u,2u}){
        Image im{width,width==800?600:width*9/16,{}};
        im.pixels.resize(std::size_t(im.width)*im.height*4);
        for(std::size_t i=0;i<im.pixels.size();++i){
            auto v=std::uint8_t((i*3569+i/191)^(i>>3));
            im.pixels[i]=(i%4==3&&(!mode||(mode==1&&i%128>3)))?255:v;
        }
        auto previous=present(im);
        std::vector<double> samples;
        for(unsigned i=0;i<32;++i){
            const auto start=Clock::now();
            auto next=present(im);
            previous=std::move(next);
            const auto us=std::chrono::duration<double,std::micro>(Clock::now()-start).count();
            if(i>=3)samples.push_back(us);
        }
        auto bytes=CGDataProviderCopyData(CGImageGetDataProvider(previous.get()));
        if(!bytes||CFDataGetLength(bytes)!=CFIndex(im.pixels.size()))return 1;
        const auto* p=CFDataGetBytePtr(bytes);
        for(std::size_t i=0;i<im.pixels.size();i+=4){
            unsigned a=im.pixels[i+3];
            if(p[i+3]!=a)return 2;
            for(unsigned j=0;j<3;++j)if(p[i+j]!=(a*im.pixels[i+j]+127)/255)return 3;
        }
        CFRelease(bytes);
        std::sort(samples.begin(),samples.end());
        std::cout<<width<<" "<<mode<<" "<<samples[14]<<"\n";
    }
}
