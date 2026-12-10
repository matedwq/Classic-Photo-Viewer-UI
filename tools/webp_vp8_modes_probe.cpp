#include "webp_vp8.hpp"
#include <fstream>
#include <iostream>
#include <stdexcept>
int main(int argc,char** argv){try{
    if(argc!=2)throw std::runtime_error("usage: webp_vp8_modes_probe file.webp");
    std::ifstream in(argv[1],std::ios::binary|std::ios::ate);
    if(!in)throw std::runtime_error("open");
    auto n=in.tellg();if(n<0||n>std::streamoff(256u*1024u*1024u))throw std::runtime_error("input size");
    std::vector<std::uint8_t> b(static_cast<std::size_t>(n));in.seekg(0);
    if(!b.empty()&&!in.read(reinterpret_cast<char*>(b.data()),static_cast<std::streamsize>(b.size())))throw std::runtime_error("read");
    const auto c=cpv::parse_webp(b);
    if(c.animated||c.frames.size()!=1||c.frames[0].codec!=cpv::WebpCodec::vp8)throw std::runtime_error("not static VP8");
    auto f=c.frames[0];const auto m=cpv::read_vp8_modes(std::span<const std::uint8_t>(b).subspan(f.image.offset,f.image.size));
    std::cout<<m.header.width<<' '<<m.header.height<<' '<<m.mb_width<<' '<<m.mb_height<<' '<<m.use_skip<<' '<<m.skip_probability<<'\n';
    for(auto p:m.coefficient_probabilities)std::cout<<unsigned(p)<<' ';std::cout<<'\n';
    for(const auto& mb:m.macroblocks){
        std::cout<<unsigned(mb.segment)<<' '<<mb.skip<<' '<<unsigned(mb.y)<<' '<<unsigned(mb.uv);
        for(auto v:mb.subblock)std::cout<<' '<<unsigned(v);
        std::cout<<'\n';
    }
    return 0;
}catch(const std::exception& ex){std::cerr<<ex.what()<<'\n';return 1;}}
