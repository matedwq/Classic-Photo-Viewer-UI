// Compare native decode and presentation separately. Generate inputs once
// and always verify every displayed pixel, independent of the timer.
#include "benchmark_encode.hpp"
#include "benchmark_decode.hpp"
#include <iostream>
#include <iomanip>
#include <string>
using namespace cpv;
using namespace cpv::bench;
int main(int argc,char** argv)try{
    using namespace cpv::bench::detail;
    const int runs=argc==2?std::stoi(argv[1]):7;
    for(unsigned id:{13,14,15}){
        auto bytes=encode::make(id);
        for(int i=0;i<runs;++i){
            auto trial=[&](auto player,double start){
                double prepare=now()-start;
                double advance=0;
                Digest pixels;
                for(unsigned frame=0;frame<cases[id].frames;++frame){
                    if(frame){
                        double stamp=now();
                        if(!player.advance()||player.index()!=frame)throw std::runtime_error("sequence");
                        advance+=now()-stamp;
                    }
                    const auto& im=player.image();
                    if(im.width!=cases[id].w||im.height!=cases[id].h||im.pixels.size()!=4ull*im.width*im.height)
                        throw std::runtime_error("dimensions");
                    pixels.observe(im.pixels);
                }
                std::cout<<id<<" "<<i<<" "<<pixels.value()<<" "<<std::fixed<<std::setprecision(5)
                         <<prepare<<" "<<advance<<" "<<memory(false)<<"\n";
            };
            double start=now();
#ifdef CPV_VIEWER_ROWS
            bool recovered=false;
            if(id==14)trial(WebpPlayback(prepare_webp_viewer(std::vector<std::uint8_t>(bytes))),start);
            else if(id==15)trial(ApngPlayback(prepare_apng_viewer(bytes,recovered)),start);
            else trial(GifPlayback(prepare_gif_viewer(bytes,recovered)),start);
            if(recovered)return 2;
#else
            if(id==13)trial(GifPlayback(decode_gif(bytes)),start);
            else if(id==14)trial(WebpPlayback(prepare_webp_playback(bytes)),start);
            else trial(ApngPlayback(decode_apng(bytes)),start);
#endif
        }
    }
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
