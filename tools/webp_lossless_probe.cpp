#include "webp_container.hpp"
#include "webp_lossless.hpp"
#include <fstream>
#include <iostream>
#include <stdexcept>
int main(int argc,char** argv){try{
    if(argc!=3)throw std::runtime_error("usage: webp_lossless_probe file output.bgra");
    std::ifstream in(argv[1],std::ios::binary|std::ios::ate);
    if(!in)throw std::runtime_error("open");
    auto n=in.tellg();if(n<0||n>std::streamoff(256u*1024u*1024u))throw std::runtime_error("input limit");
    std::vector<std::uint8_t> b(static_cast<std::size_t>(n));in.seekg(0);
    if(!b.empty()&&!in.read(reinterpret_cast<char*>(b.data()),static_cast<std::streamsize>(b.size())))throw std::runtime_error("read");
    auto c=cpv::parse_webp(b);
    if(c.animated||c.frames.size()!=1||c.frames[0].codec!=cpv::WebpCodec::vp8l)throw std::runtime_error("not static VP8L");
    auto f=c.frames[0];auto im=cpv::decode_webp_lossless(std::span<const std::uint8_t>(b).subspan(f.image.offset,f.image.size));
    std::ofstream out(argv[2],std::ios::binary|std::ios::trunc);
    for(auto v:{im.width,im.height})for(unsigned i=0;i<4;++i)out.put(static_cast<char>(v>>(8*i)));
    out.write(reinterpret_cast<const char*>(im.pixels.data()),static_cast<std::streamsize>(im.pixels.size()));
    if(!out)throw std::runtime_error("write");return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
