// Test-only entry point in a disposable copy of each AppKit build.
#define main viewer_entry_point
#include "viewer.cpp"
#undef main
#include "benchmark_encode.hpp"
#include "png.hpp"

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
    for(unsigned id:{13,14,15}){
        auto input=cpv::bench::encode::make(id);
        auto m=std::make_shared<Media>();
        m->path="animation";
        m->decode(std::move(input));
        auto first=prepare(*m);
        if(!first.animated)return 2;
        s.path=m->path;s.media=std::move(m);s.suspended=false;
        show(std::move(first),true);
        s.playing=false;
        schedule();
        // At least one frame interval passes while paused.
        auto held=s.front.image;
        pump(Clock::now()+90ms);
        if(s.front.image!=held)return 3;
        s.playing=true;
        s.deadline=Clock::now()+std::chrono::nanoseconds(s.front.delayNS);
        schedule();
        std::array<std::uint32_t,12> sequence{};
        for(unsigned n=0;n<25;++n){
            auto pixels=CGDataProviderCopyData(CGImageGetDataProvider(held.get()));
            if(!pixels)return 4;
            auto crc=cpv::image_crc32({CFDataGetBytePtr(pixels),std::size_t(CFDataGetLength(pixels))});
            CFRelease(pixels);
            if(n<12)sequence[n]=crc;
            else if(sequence[n%12]!=crc)return 5;
            if(n==24)break;
            const auto due=s.deadline;
            while(held==s.front.image&&Clock::now()<due+3s)
                CFRunLoopRunInMode(kCFRunLoopDefaultMode,.0005,true);
            auto now=Clock::now();
            if(held==s.front.image||!s.front.image||now<due)return 6;
            held=s.front.image;
            std::cout<<"present "<<id<<" "<<n<<" "<<crc<<" "
                     <<std::chrono::duration<double,std::milli>(now-due).count()<<"\n";
        }
        s.playing=false;schedule();
        pump(Clock::now()+80ms);
    }
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
