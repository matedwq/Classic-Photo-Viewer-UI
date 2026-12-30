// Compare viewer playback with a displayed image and up to three successors.
// Read each frame back before eviction, outside the preparation timer.
#include "animation_surface.hpp"
#include "benchmark_encode.hpp"
#include "benchmark_decode.hpp"
#include <chrono>
#include <deque>
#include <iomanip>
#include <iostream>
using namespace cpv;
using namespace cpv::mac;
namespace {
using Clock=std::chrono::steady_clock;
double ms(Clock::time_point t){
    return std::chrono::duration<double,std::milli>(Clock::now()-t).count();
}
void test(unsigned key){
    const auto input=bench::encode::make(key);
    for(unsigned pass=0;pass<6;++pass){
        bench::detail::Digest digest;
        std::deque<Picture> queue;
        auto verify=[&]{
            auto image=queue.front().get();
            const auto count=4*CGImageGetWidth(image)*CGImageGetHeight(image);
            auto data=CGDataProviderCopyData(CGImageGetDataProvider(image));
            if(!data)throw std::runtime_error("Frame readback");
            if(std::size_t(CFDataGetLength(data))!=count){
                CFRelease(data);
                throw std::runtime_error("Frame length");
            }
            digest.observe({CFDataGetBytePtr(data),count});
            CFRelease(data);
        };
        auto bytes=input;
        bool partial=false;
        std::shared_ptr<ViewerPlayback> player;
        double total=0,delivery=0;
        {
#ifdef CPV_RECYCLE
            AnimationBuffers buffers;
#endif
            auto t=Clock::now();
            if(key==13)player=std::make_shared<ViewerPlayback>(prepare_gif_viewer(bytes,partial));
            if(key==14)player=std::make_shared<ViewerPlayback>(prepare_webp_viewer(std::move(bytes)));
            if(key==15)player=std::make_shared<ViewerPlayback>(prepare_apng_viewer(bytes,partial));
            total=ms(t);
            if(!player||partial)throw std::runtime_error("Animation");
            for(unsigned i=0;i<12;++i){
                if(queue.size()==4)verify();
                t=Clock::now();
                if(queue.size()==4)queue.pop_front();
                if(i&&!player->advance())throw std::runtime_error("Early stop");
                if(i!=player->index())throw std::runtime_error("Index");
#ifdef CPV_RECYCLE
                queue.emplace_back(animation_surface(player,&buffers));
#else
                queue.emplace_back(animation_surface(player));
#endif
                delivery+=ms(t);
            }
        }
        player.reset();
        while(!queue.empty()){
            verify();
            queue.pop_front();
        }
        std::cout<<key<<' '<<pass<<' '<<digest.value()<<' '<<total+delivery<<' '<<delivery<<'\n';
    }
}
}
int main()try{
    std::cout<<std::fixed<<std::setprecision(6);
    for(auto key:{13u,14u,15u})test(key);
}catch(const std::exception& e){
    std::cerr<<e.what()<<'\n';
    return 1;
}
