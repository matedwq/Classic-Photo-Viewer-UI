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
        std::ifstream file("poster.gif",std::ios::binary|std::ios::ate);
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
        if(bitmap.width!=256||bitmap.height!=256)return 4;
        digest.observe(bitmap.pixels);
        const auto start=now();
        auto decoded=prepare_gif_viewer(bytes,partial);
        if(partial||decoded.frames().size()!=frames)return 5;
        GifPlayback play(std::move(decoded));
        const auto initial=now()-start;
        double elapsed=initial;
        for(unsigned frame=0;frame<frames;++frame){
            if(frame){
                const auto at=now();
                if(!play.advance())return 6;
                elapsed+=now()-at;
            }
            if(play.index()!=frame||play.image().width!=512||play.image().height!=512)return 7;
            digest.observe(play.image().pixels);
        }
        std::cout<<digest.value()<<" "<<thumbnail<<" "<<initial<<" "<<elapsed<<std::endl;
    }
    return 0;
}catch(const std::exception& e){
    std::cerr<<e.what()<<'\n';
    return 1;
}
