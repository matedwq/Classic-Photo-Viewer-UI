// Test-only full-canvas dump; two cycles, no GUI or timing.
#include "apng_canvas.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
int main(int argc,char** argv){try{
    if(argc!=3)throw std::runtime_error("usage: apng_canvas_probe input.png output.bgra");
    std::ifstream in(std::filesystem::path(argv[1]),std::ios::binary|std::ios::ate);
    if(!in)throw std::runtime_error("input open");
    auto size=in.tellg();if(size<=0||size>std::streamoff(64u*1024u*1024u))throw std::runtime_error("input limit");
    std::vector<std::uint8_t> b(static_cast<std::size_t>(size));in.seekg(0);
    if(!in.read(reinterpret_cast<char*>(b.data()),static_cast<std::streamsize>(b.size())))throw std::runtime_error("input read");
    auto a=cpv::decode_apng(b);cpv::ApngCanvas canvas(a.width,a.height);
    std::ofstream out(std::filesystem::path(argv[2]),std::ios::binary|std::ios::trunc);
    for(auto n:{a.width,a.height,static_cast<std::uint32_t>(a.frames.size()),a.plays})
        for(unsigned k=0;k<4;++k)out.put(static_cast<char>(n>>(8*k)));
    for(unsigned loop=0;loop<2;++loop){
        canvas.reset();
        for(const auto& f:a.frames){
            const auto& im=canvas.show(f);
            out.write(reinterpret_cast<const char*>(im.pixels.data()),static_cast<std::streamsize>(im.pixels.size()));
        }
    }
    if(!out)throw std::runtime_error("output");return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
