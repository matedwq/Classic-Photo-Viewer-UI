// Time the Apple viewer's actual frame handoff separately from CPV-2.
// Retain the first cycle, then verify every provider after releasing the player.
#include "animation_surface.hpp"
#include "benchmark_encode.hpp"
#include "benchmark_decode.hpp"
#include <chrono>
#include <iostream>
#include <iomanip>

using namespace cpv;
using namespace cpv::mac;
namespace {
using Clock=std::chrono::steady_clock;
double elapsed(Clock::time_point start){
    return std::chrono::duration<double,std::milli>(Clock::now()-start).count();
}
void verify(const Picture& image,bench::detail::Digest& digest){
    auto data=CGDataProviderCopyData(CGImageGetDataProvider(image.get()));
    if(!data)throw std::runtime_error("readback");
    auto size=std::size_t(CFDataGetLength(data));
    if(size!=4*CGImageGetWidth(image.get())*CGImageGetHeight(image.get())){
        CFRelease(data);
        throw std::runtime_error("size");
    }
    digest.observe({CFDataGetBytePtr(data),size});
    CFRelease(data);
}
void run(unsigned n){
    const auto bytes=bench::encode::make(n);
    for(int k=0;k<6;++k){
        auto input=bytes;
        bench::detail::Digest digest;
        double decode=0,advance=0,convert=0;
        if(n<13){
            auto start=Clock::now();
            auto image=decode_image(input);
            decode=elapsed(start);
            digest.observe(image.pixels);
        }else{
            std::vector<Picture> held;
            held.reserve(12);
            bool partial=false;
            std::shared_ptr<ViewerPlayback> player;
            auto start=Clock::now();
            if(n==13)player=std::make_shared<ViewerPlayback>(prepare_gif_viewer(input,partial));
            if(n==14)player=std::make_shared<ViewerPlayback>(prepare_webp_viewer(std::move(input)));
            if(n==15)player=std::make_shared<ViewerPlayback>(prepare_apng_viewer(input,partial));
            decode=elapsed(start);
            if(partial||!player)throw std::runtime_error("partial");
            for(unsigned i=0;i<12;++i){
                if(i){
                    auto tick=Clock::now();
                    if(!player->advance())throw std::runtime_error("advance");
                    advance+=elapsed(tick);
                }
                if(player->index()!=i)throw std::runtime_error("index");
                auto tick=Clock::now();
                auto frame=animation_surface(player);
                convert+=elapsed(tick);
                held.push_back(std::move(frame));
            }
            player.reset();
            for(auto& frame:held)verify(frame,digest);
        }
        if(n>=13){
            auto t=bench::detail::decode(bytes,bench::cases.at(n),bench::animation,{});
            std::cout<<n+10<<' '<<k<<' '<<t.pixels.value()<<' '<<t.ms<<" 0 0\n";
        }
        std::cout<<n<<' '<<k<<' '<<digest.value()<<' '<<decode<<' '<<advance<<' '<<convert<<'\n';
    }
}
}
int main()try{
    std::cout<<std::fixed<<std::setprecision(6);
    for(unsigned n:{0,4,6,13,14,15})run(n);
    return 0;
}catch(const std::exception& e){
    std::cerr<<e.what()<<'\n';
    return 1;
}
