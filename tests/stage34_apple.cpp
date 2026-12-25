// Measure the native display handoff separately from entropy decoding.
#include "benchmark_encode.hpp"
#include "viewer_playback.hpp"
#include "pixel_ops.hpp"
#include "cocoa.hpp"
#include <algorithm>
#include <chrono>
#include <cstring>
#include <iostream>
#ifndef CPV_REFERENCE_APPLE
#include "animation_surface.hpp"
#else
namespace cpv::mac {
// 1.2.4 prepare() owns one premultiplied surface per presentation.
inline Picture animation_surface(const std::shared_ptr<ViewerPlayback>& playback){
    const auto& im=playback->image();
    auto surface=std::make_unique_for_overwrite<std::uint8_t[]>(im.pixels.size());
    auto* bytes=surface.get();
    pixel_ops::convert(im.pixels.data(),bytes,im.pixels.size()/4,pixel_ops::Op::premultiply);
    return make_picture(im.width,im.height,std::move(surface),bytes,im.pixels.size());
}
}
#endif

int main(){
    using namespace cpv;
    using namespace cpv::mac;
    using Timer=std::chrono::steady_clock;
    auto data=bench::encode::make(13);
    auto player=std::make_shared<ViewerPlayback>(decode_gif(data));
    std::vector<double> samples;
    std::vector<Picture> held;
    std::vector<std::vector<std::uint8_t>> original;
    for(int cycle=0;cycle<=16;++cycle){
        double ms=0;
        for(unsigned i=0;i<12;++i){
            auto start=Timer::now();
            if((i||cycle)&&!player->advance())return 1;
            auto frame=animation_surface(player);
            ms+=std::chrono::duration<double,std::milli>(Timer::now()-start).count();
            if(player->index()!=i||!frame)return 2;
            if(!cycle){
                held.push_back(frame);
                original.push_back(player->image().pixels);
            }
        }
        if(cycle)samples.push_back(ms);
    }
    // Retained providers, including ones made from indexed frames, must
    // survive many advances and dropping the caller's last playback handle.
    player.reset();
    for(std::size_t i=0;i<held.size();++i){
        auto raw=CGDataProviderCopyData(CGImageGetDataProvider(held[i].get()));
        if(!raw)return 3;
        const auto& expected=original[i];
        bool ok=std::size_t(CFDataGetLength(raw))==expected.size()&&
                !std::memcmp(CFDataGetBytePtr(raw),expected.data(),expected.size());
        CFRelease(raw);
        if(!ok)return 4;
    }
    std::sort(samples.begin(),samples.end());
    std::cout<<(samples[7]+samples[8])/2<<" "<<samples.back()<<" PASS\n";
}
