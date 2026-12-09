#include "gif_playback.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
int main(int argc,char** argv){try{
    if(argc!=3)throw std::runtime_error("usage: gif_canvas_probe input.gif output.bgra");
    std::ifstream in(std::filesystem::path(argv[1]),std::ios::binary|std::ios::ate);
    if(!in)throw std::runtime_error("input");
    auto size=in.tellg();if(size<=0||size>std::streamoff(64u*1024u*1024u))throw std::runtime_error("input size");
    std::vector<std::uint8_t> b(static_cast<std::size_t>(size));in.seekg(0);
    if(!in.read(reinterpret_cast<char*>(b.data()),static_cast<std::streamsize>(b.size())))throw std::runtime_error("read");
    auto g=cpv::decode_gif(b);cpv::GifCanvas canvas(g);
    std::ofstream out(std::filesystem::path(argv[2]),std::ios::binary|std::ios::trunc);
    const std::uint32_t loop=g.loop_count?*g.loop_count:0xffffffffu;
    for(auto n:{g.width,g.height,static_cast<std::uint32_t>(g.frames.size()),loop})
        for(unsigned k=0;k<4;++k)out.put(static_cast<char>(n>>(8*k)));
    for(unsigned i=0;i<2;++i){
        canvas.reset();
        for(const auto& f:g.frames){
            const auto& im=canvas.show(f);
            for(std::size_t j=0;j<im.pixels.size();j+=4)
                for(unsigned k=0;k<4;++k)out.put(static_cast<char>(im.pixels[j+3]?im.pixels[j+k]:0));
        }
    }
    if(!out)throw std::runtime_error("write");return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
