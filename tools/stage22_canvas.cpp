// Microbenchmark of the composition step only, after the source was decoded.
// Build this file unchanged with either set of canvas sources.
#include "gif_playback.hpp"
#include "webp_canvas.hpp"
#include "apng_canvas.hpp"
#include <algorithm>
#include <chrono>
#include <iostream>
#include <utility>

using namespace cpv;
using Clock=std::chrono::steady_clock;
static constexpr unsigned w=1920,h=1080;
template<class Canvas, class Frame>
void run(const char* kind, Canvas canvas, Frame frame){
    frame.image={w,h,std::vector<std::uint8_t>(w*h*4)};
    for(size_t i=0;i<frame.image.pixels.size();++i)
        frame.image.pixels[i]=(i%4==3)?255:std::uint8_t(i*71+i/77);
    std::vector<double> times;
    std::uint64_t checksum=0;
    for(unsigned i=0;i<35;++i){
        // A moved frame is consumed. Prepare the next source outside timing.
        auto input=frame;
        input.image.pixels[0]=std::uint8_t(i);
        auto begin=Clock::now();
        const auto& result=canvas.show(std::move(input));
        auto elapsed=std::chrono::duration<double,std::micro>(Clock::now()-begin).count();
        if(i>=4)times.push_back(elapsed);
        if(result.pixels.size()!=frame.image.pixels.size()||result.pixels[0]!=i)
            throw std::runtime_error("Frame mismatch");
        if(i==34)for(auto c:result.pixels)checksum=checksum*31+c;
    }
    std::sort(times.begin(),times.end());
    std::cout<<kind<<" "<<times[times.size()/2]<<" "<<checksum<<"\n";
}
int main(){
    Gif g;g.width=w;g.height=h;g.frames.resize(1);
    run("GIF",GifCanvas(g),GifFrame{});
    ApngFrame png;png.dispose=ApngDispose::background;
    run("APNG",ApngCanvas(w,h),png);
    WebpAnimationFrame web;web.no_blend=true;
    run("WebP",WebpCanvas(w,h),web);
}
