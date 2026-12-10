#include "webp_container.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
int main(int argc,char** argv){try{
    if(argc!=2)throw std::runtime_error("usage: webp_container_probe file");
    std::ifstream in(std::filesystem::path(argv[1]),std::ios::binary|std::ios::ate);
    if(!in)throw std::runtime_error("open");
    auto n=in.tellg();if(n<0||n>std::streamoff(256u*1024u*1024u))throw std::runtime_error("input limit");
    std::vector<std::uint8_t> b(static_cast<std::size_t>(n));in.seekg(0);
    if(!b.empty()&&!in.read(reinterpret_cast<char*>(b.data()),static_cast<std::streamsize>(b.size())))throw std::runtime_error("read");
    auto c=cpv::parse_webp(b);
    std::cout<<c.width<<' '<<c.height<<' '<<c.frames.size()<<' '<<c.animated<<' '<<c.alpha_flag<<'\n';
    for(auto f:c.frames)std::cout<<f.width<<' '<<f.height<<' '<<(f.codec==cpv::WebpCodec::vp8l)<<' '<<f.alpha.has_value()<<' '<<f.image.offset<<' '<<f.image.size<<'\n';
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
