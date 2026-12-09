#include "gif.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
int main(int argc,char** argv){try{
    if(argc!=3)throw std::runtime_error("usage: gif_decode_probe input.gif output.bgra");
    std::ifstream in(std::filesystem::path(argv[1]),std::ios::binary|std::ios::ate);
    if(!in)throw std::runtime_error("input");
    auto size=in.tellg();if(size<=0||size>std::streamoff(64u*1024u*1024u))throw std::runtime_error("input size");
    std::vector<std::uint8_t> b(static_cast<std::size_t>(size));in.seekg(0);
    if(!in.read(reinterpret_cast<char*>(b.data()),static_cast<std::streamsize>(b.size())))throw std::runtime_error("read");
    auto gif=cpv::decode_gif(b);
    if(gif.frames.size()!=1||gif.frames[0].x||gif.frames[0].y)throw std::runtime_error("expected one full frame");
    const auto& im=gif.frames[0].image;
    if(im.width!=gif.width||im.height!=gif.height)throw std::runtime_error("partial frame");
    std::ofstream out(std::filesystem::path(argv[2]),std::ios::binary|std::ios::trunc);
    for(auto n:{im.width,im.height})for(unsigned k=0;k<4;++k)out.put(static_cast<char>(n>>(8*k)));
    out.write(reinterpret_cast<const char*>(im.pixels.data()),static_cast<std::streamsize>(im.pixels.size()));
    if(!out)throw std::runtime_error("write");return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
