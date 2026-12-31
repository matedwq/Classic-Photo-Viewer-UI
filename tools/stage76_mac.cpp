// Qualification only. One fresh native process per file. The first request
// uses the Apple provider, as does the immediate repeat. The viewer measures
// one whole loop without sleeping, with pixel readback outside the timer.
#include "media.hpp"
#include "benchmark_decode.hpp"
#include "benchmark_encode.hpp"
#include <iomanip>
#include <iostream>
#include <sys/resource.h>

int main(int argc,char** argv)try{
    using namespace cpv;
    using namespace cpv::bench::detail;
    if(argc!=4)return 2;
    const std::string kind=argv[1];
    const unsigned count=std::stoul(argv[2]);
    if(kind=="generate"){
        const auto bytes=bench::encode::make(count);
        std::ofstream file(argv[3],std::ios::binary);
        file.write(reinterpret_cast<const char*>(bytes.data()),bytes.size());
        file.close();
        return file?0:3;
    }
    Digest digest;
    std::cout<<std::setprecision(12);
    for(unsigned edge:{256,256,96,128,512,1024}){
        const auto start=now();
        auto thumb=mac::thumbnail(argv[3],edge);
        const double time=now()-start;
        if(!thumb.width||!thumb.height||std::max(thumb.width,thumb.height)>edge||
           thumb.pixels.size()!=4ull*thumb.width*thumb.height)return 4;
        std::cout<<time<<' ';
        digest.observe(thumb.pixels);
    }
    if(count){
        std::ifstream file(argv[3],std::ios::ate|std::ios::binary);
        const auto size=file.tellg();
        if(size<=0||size>(32u<<20))return 5;
        std::vector<std::uint8_t> bytes(static_cast<std::size_t>(size));
        if(!file.seekg(0).read(reinterpret_cast<char*>(bytes.data()),size))return 6;
        bool partial=false;
        const auto start=now();
        auto verify=[&](auto player){
            double initial=now()-start,total=initial;
            for(unsigned i=0;i<count;++i){
                if(i){
                    const auto t=now();
                    if(!player.advance())throw std::runtime_error("short playback");
                    total+=now()-t;
                }
                if(player.index()!=i||!player.delay_ms())throw std::runtime_error("timeline");
                digest.observe(player.image().pixels);
                const auto delay=player.delay_ms();
                digest.observe(std::span(reinterpret_cast<const std::uint8_t*>(&delay),sizeof delay));
            }
            std::cout<<initial<<' '<<total<<' ';
        };
        if(kind=="webp"){
            auto a=prepare_webp_viewer(std::move(bytes));
            if(a.partial||a.frames.size()!=count)return 7;
            verify(WebpPlayback(std::move(a)));
        }else{
            auto a=prepare_apng_viewer(bytes,partial);
            if(partial||a.frames.size()!=count)return 8;
            verify(ApngPlayback(std::move(a)));
        }
    }
    rusage usage{};
    if(getrusage(RUSAGE_SELF,&usage))return 9;
    std::cout<<usage.ru_maxrss<<' '<<digest.value()<<'\n';
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
