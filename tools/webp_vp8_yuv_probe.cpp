#include "webp_vp8.hpp"
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string_view>
int main(int argc,char** argv){try{
    const bool filtered=argc==4&&std::string_view(argv[3])=="--filtered";
    if(argc!=3&&!filtered)throw std::runtime_error("usage: yuv_probe input.webp output.yuv [--filtered]");
    std::ifstream in(argv[1],std::ios::binary|std::ios::ate);if(!in)throw std::runtime_error("open");
    auto n=in.tellg();if(n<0||n>std::streamoff(256u*1024u*1024u))throw std::runtime_error("size");
    std::vector<std::uint8_t> b(static_cast<std::size_t>(n));in.seekg(0);
    if(!b.empty()&&!in.read(reinterpret_cast<char*>(b.data()),static_cast<std::streamsize>(b.size())))throw std::runtime_error("read");
    auto c=cpv::parse_webp(b);
    if(c.animated||c.frames.size()!=1||c.frames[0].codec!=cpv::WebpCodec::vp8)throw std::runtime_error("not static VP8");
    auto f=c.frames[0];auto data=std::span<const std::uint8_t>(b).subspan(f.image.offset,f.image.size);
    auto p=filtered?cpv::decode_vp8_filtered(data):cpv::decode_vp8_unfiltered(data);
    std::ofstream out(argv[2],std::ios::binary|std::ios::trunc);
    for(auto v:{p.y.width,p.y.height})for(unsigned k=0;k<4;++k)out.put(static_cast<char>(v>>(8*k)));
    for(const auto* q:{&p.y,&p.u,&p.v})for(unsigned y=0;y<q->height;++y)
        out.write(reinterpret_cast<const char*>(q->pixels.data()+std::size_t(y)*q->stride),q->width);
    if(!out)throw std::runtime_error("write");
    return 0;
}catch(const std::exception& ex){std::cerr<<ex.what()<<'\n';return 1;}}
