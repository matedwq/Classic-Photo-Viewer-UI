#include "webp_vp8.hpp"
#include <fstream>
#include <iostream>
#include <stdexcept>
int main(int argc,char** argv){try{
    if(argc!=3)throw std::runtime_error("usage: color_probe input.webp output.bgra");
    std::ifstream in(argv[1],std::ios::binary|std::ios::ate);if(!in)throw std::runtime_error("open");
    auto n=in.tellg();if(n<0||n>std::streamoff(256u*1024u*1024u))throw std::runtime_error("size");
    std::vector<std::uint8_t> b(static_cast<std::size_t>(n));in.seekg(0);
    if(!b.empty()&&!in.read(reinterpret_cast<char*>(b.data()),static_cast<std::streamsize>(b.size())))throw std::runtime_error("read");
    auto c=cpv::parse_webp(b);
    if(c.animated||c.frames.size()!=1||c.frames[0].codec!=cpv::WebpCodec::vp8)throw std::runtime_error("not static VP8");
    auto f=c.frames[0];auto im=cpv::decode_vp8(std::span<const std::uint8_t>(b).subspan(f.image.offset,f.image.size));
    std::ofstream out(argv[2],std::ios::binary|std::ios::trunc);
    for(auto v:{im.width,im.height})for(unsigned k=0;k<4;++k)out.put(static_cast<char>(v>>(8*k)));
    out.write(reinterpret_cast<const char*>(im.pixels.data()),static_cast<std::streamsize>(im.pixels.size()));
    if(!out)throw std::runtime_error("write");
    return 0;
}catch(const std::exception& ex){std::cerr<<ex.what()<<'\n';return 1;}}
