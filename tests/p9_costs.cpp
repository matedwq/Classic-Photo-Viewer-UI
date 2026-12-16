// Portable timing probe for P9.3. Run in Release. Timings are informational.
#include "app_icon.hpp"
#include "app_icon_mesh.hpp"
#include <algorithm>
#include <chrono>
#include <cstring>
#include <iostream>
#include <stdexcept>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif
namespace cpv::study { Image toolbarScene(int,int); }
namespace {
using Clock=std::chrono::steady_clock;
using cpv::Image;
constexpr int count=15;
using Samples=std::array<double,count>;

double us(Clock::time_point start) {
    return std::chrono::duration<double,std::micro>(Clock::now()-start).count();
}
void report(const char* label,Samples times) {
    std::sort(times.begin(),times.end());
    std::cout<<" "<<label<<"_us="<<times[count/2];
}
template<class Render> void probe(const char* label,int size,Render render) {
    const auto start=Clock::now();
    const Image ref=render();
    const double first=us(start);
    if(ref.pixels.empty()) throw std::runtime_error("empty probe");
    std::vector<std::uint8_t> dest(ref.pixels.size());
    Samples rebuild{},copy{};
    for (auto& elapsed:rebuild) {
        auto begin=Clock::now();
        const auto frame=render();
        elapsed=us(begin);
        if(frame.pixels!=ref.pixels) throw std::runtime_error("inconsistent render");
    }
    for (auto& elapsed:copy) {
        auto begin=Clock::now();
        std::memcpy(dest.data(),ref.pixels.data(),dest.size());
        elapsed=us(begin);
        if(dest!=ref.pixels) throw std::runtime_error("inconsistent copy");
    }
    std::cout<<label<<" "<<size<<" "<<ref.width<<"x"<<ref.height
             <<" bytes="<<ref.pixels.size()<<" first_us="<<first;
    report("render",rebuild);
    report("copy",copy);
    std::cout<<"\n";
}
#ifdef _WIN32
void legacyIcon(int size) {
    // Same module-resource call and flags as the 0.0.5.3 dialog helper.
    Samples times{};
    for(auto& elapsed:times) {
        auto start=Clock::now();
        auto h=static_cast<HICON>(LoadImageW(GetModuleHandleW(nullptr),
            MAKEINTRESOURCEW(101),IMAGE_ICON,size,size,LR_DEFAULTCOLOR));
        elapsed=us(start);
        if(!h || !DestroyIcon(h)) throw std::runtime_error("legacy resource");
    }
    std::cout<<"Legacy HICON "<<size;
    report("load",times);
    std::cout<<"\n";
}
#endif
}
int main() {
    using namespace cpv::app_icon;
    std::cout<<"Mesh bytes="<<sizeof(landscape::points)+sizeof(landscape::geometry)
             <<" vertices="<<std::size(landscape::points)
             <<" triangles="<<std::size(landscape::geometry)<<"\n";
    std::size_t total=0;
    for(int n:sizes) total+=std::size_t(n)*n*4;
    std::cout<<"All 50 uncompressed BGRA frames: "<<total<<" bytes\n";
    for(int n:{16,32,80,160,256}) {
        probe("Vector icon",n,[=]{return render(n);});
#ifdef _WIN32
        legacyIcon(n);
#endif
    }
    for(int dpi:{96,144,192,288,480}) {
        const int w=dpi==96?310:(386*dpi+60)/120,h=dpi==96?51:(64*dpi+60)/120;
        probe("Vector panel",dpi,[=]{return cpv::study::toolbarScene(w,h);});
    }
}
