// Test-only entry point in disposable AppKit builds. Observe the actual
// publication in show(). A polling loop can miss a transition when several
// events are serviced together, or when an image checksum takes too long.
namespace cpv::mac { void record_presentation(bool reset); }
#define main viewer_entry_point
#include "viewer.cpp"
#undef main
#include "benchmark_encode.hpp"
#include "png.hpp"

namespace cpv::mac {
namespace {
struct Presented {
    Picture image;
    std::size_t index{};
    double late{};
};
std::array<Presented,25> frames;
unsigned countShown{};
}
void record_presentation(bool reset){
    auto& s=ui();
    const auto now=Clock::now();
    if(countShown>=frames.size()||reset!=(countShown==0)||!s.media||!s.media->animation)
        throw std::logic_error("unexpected presentation");
    frames[countShown++]={s.front.image,s.media->animation->index(),
        reset?0.:std::chrono::duration<double,std::milli>(now-s.deadline).count()};
    if(countShown==frames.size())s.playing=false;
}
}

int main()try{
    using namespace cpv::mac;
    Pool pool;
    build();
    auto& s=ui();
    send(s.app,"finishLaunching");
    auto pump=[](auto until){
        do{CFRunLoopRunInMode(kCFRunLoopDefaultMode,.0005,true);}while(Clock::now()<until);
    };
    pump(Clock::now()+250ms);
    for(unsigned inputId:{13,14,15}){
        std::cerr<<"Checking input "<<inputId<<'\n';
        auto input=cpv::bench::encode::make(inputId);
        auto m=std::make_shared<Media>();
        m->path="animation";
        m->decode(std::move(input));
        auto first=prepare(*m);
        if(!first.animated)return 2;
        s.path=m->path;s.media=std::move(m);s.suspended=false;
        countShown=0;
        show(std::move(first),true);
        s.playing=false;
        schedule();
        pump(Clock::now()+90ms);
        if(countShown!=1||s.front.image!=frames[0].image)return 3;
        s.playing=true;
        s.deadline=Clock::now()+std::chrono::nanoseconds(s.front.delayNS);
        schedule();
        const auto end=Clock::now()+12s;
        while(countShown<frames.size()&&Clock::now()<end)
            CFRunLoopRunInMode(kCFRunLoopDefaultMode,.0005,true);
        if(countShown!=frames.size())return 4;
        // Read immutable display surfaces only after playback has stopped.
        // No pixel readback, hashing or logging in the timed interval.
        std::array<std::uint32_t,12> sequence{};
        for(unsigned n=0;n<countShown;++n){
            auto& f=frames[n];
            if(!f.image||f.index!=n%12||f.late<0){
                std::cerr<<"transition "<<n<<" index "<<f.index<<" late "<<f.late<<'\n';
                return 5;
            }
            auto pixels=CGDataProviderCopyData(CGImageGetDataProvider(f.image.get()));
            if(!pixels)return 6;
            auto crc=cpv::image_crc32({CFDataGetBytePtr(pixels),std::size_t(CFDataGetLength(pixels))});
            CFRelease(pixels);
            if(n<12)sequence[n]=crc;
            else if(sequence[n%12]!=crc){
                std::cerr<<"frame "<<n<<" changed "<<sequence[n%12]<<" to "<<crc<<'\n';
                return 7;
            }
            if(n)std::cout<<"present "<<inputId<<" "<<n-1<<" "<<crc<<" "<<f.late<<"\n";
            f.image.reset();
        }
        pump(Clock::now()+80ms);
    }
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
