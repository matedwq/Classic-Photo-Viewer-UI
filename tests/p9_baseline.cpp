// P9.1. Portable CPU baseline for P8. No GDI, disk, photo decode or window timing.
#include "embedded_graphics.hpp"
#include "toolbar_art.hpp"
#include "toolbar_scale.hpp"
#include <chrono>
#include <iostream>
#include <map>
#include <stdexcept>
namespace art = cpv::toolbar;
using Clock = std::chrono::steady_clock;
using cpv::Image;
static long long micros(Clock::time_point start) {
    return std::chrono::duration_cast<std::chrono::microseconds>(Clock::now()-start).count();
}
static std::map<std::size_t,Image> sheets;
static const Image& sheet(art::Sheet a) {
    if (!sheets.contains(a.index)) sheets[a.index]=cpv::embedded_graphics_image(a.index);
    return sheets.at(a.index);
}
static void run(int dpi) {
    const bool large=dpi>=120;
    const int base=large?120:96;
    const auto l=art::panel_layout(large);
    const auto& pieces=large?art::panelLarge:art::panelStandard;
    const auto& buttons=large?art::large:art::standard;
    std::array<const Image*,5> parts{};
    for (unsigned i=0;i<5;++i) parts[i]=&sheet(pieces[i]);
    for (auto a:buttons) (void)sheet(a);
    const int w=(int(l.width)*dpi+base/2)/base,h=(int(l.height)*dpi+base/2)/base;
    auto dx=[&](unsigned n){return int((n*w+l.width/2)/l.width);};
    auto dy=[&](unsigned n){return int((n*h+l.height/2)/l.height);};
    const bool resize=dpi!=base;
    std::array<Image,8> cache;
    auto paint=[&](bool miss) {
        unsigned sum=0;
        for (unsigned i=0;i<8;++i) {
            auto p=art::panel_background(large,parts,240,240,240);
            int x=0,y=0,cx=w,cy=h;
            if (i) {
                auto a=buttons[i<=2?i-1:i];
                auto b=l.buttons[i-1];
                art::blend_at(p,art::frame(sheet(a),a,art::State::normal),b.x,b.y);
                x=dx(b.x); y=dy(b.y); cx=dx(b.x+b.width)-x; cy=dy(b.y+b.height)-y;
            }
            // P8 recreates the composited source even when the scaled tile is cached.
            if (resize && miss) cache[i]=art::enlarged_region(p,w,h,x,y,cx,cy);
            auto& img=resize?cache[i]:p;
            if(img.pixels.empty()) throw std::runtime_error("empty tile");
            sum+=img.pixels[img.pixels.size()/2]+p.pixels[0];
        }
        return sum;
    };
    const auto ref=paint(true);
    std::cout<<"DPI "<<dpi<<" "<<w<<"x"<<h;
    for(bool miss:{true,false}) {
        std::array<long long,41> samples{};
        for(auto& t:samples) {
            auto start=Clock::now();
            auto result=paint(miss);
            t=micros(start);
            if(result!=ref) throw std::runtime_error("cache mismatch");
        }
        std::sort(samples.begin(),samples.end());
        std::cout<<(miss?" rebuild_us ":" reuse_us ")<<samples[20]<<"/"<<samples[38];
    }
    std::size_t bytes=0;
    for (auto& tile:cache) bytes+=tile.pixels.size();
    std::cout<<" scaled_bytes "<<bytes<<"\n";
}
int main() {
    const auto start=Clock::now();
    for(bool large:{false,true}) {
        for(auto a:large?art::large:art::standard) (void)sheet(a);
        for(auto a:large?art::panelLarge:art::panelStandard) (void)sheet(a);
    }
    const auto decoded=micros(start);
    std::size_t bytes=0;
    for(const auto& entry:sheets) bytes+=entry.second.pixels.size();
    std::cout<<"Atlas sheets "<<sheets.size()<<" BGRA_bytes "<<bytes<<" initial_decode_us "<<decoded<<"\n";
    if(sheets.size()!=26) return 1;
    for(int dpi:{96,106,120,130,144,154,168,178,192,216,240,288,336,384,432,480}) run(dpi);
}
