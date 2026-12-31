// Interactive worker for two pinned revisions. I/O and the complete pixel
// readback are outside the measured stream and playback intervals.
#include "benchmark_decode.hpp"
#include <fstream>
#include <iomanip>
#include <iostream>

int main()try{
    using namespace cpv;
    using namespace cpv::bench::detail;
    std::cout<<std::setprecision(12);
    unsigned frames;
    while(std::cin>>frames&&frames){
        std::ifstream file("sample.img",std::ios::binary|std::ios::ate);
        const auto size=file.tellg();
        if(size<=0||size>32*1024*1024||frames>500)return 2;
        std::vector<std::uint8_t> bytes(static_cast<std::size_t>(size));
        if(!file.seekg(0).read(reinterpret_cast<char*>(bytes.data()),size))return 3;
        bool partial=false;
        Digest digest;
        Input stream;
        stream.data=bytes;
        const auto begin=now();
        const auto bitmap=decode_thumbnail_stream(stream,256).bitmap;
        const auto thumbnail=now()-begin;
        digest.observe(bitmap.pixels);
        const auto start=now();
        auto verify=[&](auto&& play){
            const auto initial=now()-start;
            double elapsed=initial;
            for(unsigned frame=0;frame<frames;++frame){
                if(frame){
                    const auto at=now();
                    if(!play.advance())throw std::runtime_error("missing frame");
                    elapsed+=now()-at;
                }
                if(play.index()!=frame)throw std::runtime_error("playback order");
                const auto& im=play.image();
                digest.observe(im.pixels);
                digest.a^=play.delay_ms();
                digest.b^=(std::uint64_t(im.width)<<32)+im.height;
            }
            if(partial)throw std::runtime_error("partial timeline");
            std::cout<<digest.value()<<" "<<thumbnail<<" "<<initial<<" "<<elapsed<<std::endl;
        };
        if(bytes.front()=='G'){
            auto gif=prepare_gif_viewer(bytes,partial);
            if(gif.frames().size()!=frames)return 5;
            verify(GifPlayback(std::move(gif)));
        }else if(bytes.front()==137){
            auto png=prepare_apng_viewer(bytes,partial);
            if(png.frames.size()!=frames)return 6;
            verify(ApngPlayback(std::move(png)));
        }else{
            auto webp=prepare_webp_viewer(std::move(bytes));
            if(webp.frames.size()!=frames||webp.partial)return 7;
            verify(WebpPlayback(std::move(webp)));
        }
    }
    return 0;
}catch(const std::exception& e){
    std::cerr<<e.what()<<'\n';
    return 1;
}
