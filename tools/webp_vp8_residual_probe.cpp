#include "webp_vp8.hpp"
#include <fstream>
#include <iostream>
#include <stdexcept>
int main(int argc,char** argv){try{
    if(argc!=3)throw std::runtime_error("usage: residual_probe input.webp output.bin");
    std::ifstream in(argv[1],std::ios::binary|std::ios::ate);
    if(!in)throw std::runtime_error("open");
    auto n=in.tellg();if(n<0||n>std::streamoff(256u*1024u*1024u))throw std::runtime_error("input limit");
    std::vector<std::uint8_t> b(static_cast<std::size_t>(n));in.seekg(0);
    if(!b.empty()&&!in.read(reinterpret_cast<char*>(b.data()),static_cast<std::streamsize>(b.size())))throw std::runtime_error("read");
    auto c=cpv::parse_webp(b);
    if(c.animated||c.frames.size()!=1||c.frames[0].codec!=cpv::WebpCodec::vp8)throw std::runtime_error("not static VP8");
    const auto f=c.frames[0];const auto v=cpv::read_vp8_residuals(std::span<const std::uint8_t>(b).subspan(f.image.offset,f.image.size));
    std::ofstream out(argv[2],std::ios::binary|std::ios::trunc);
    auto put=[&](std::int32_t x){for(unsigned i=0;i<4;++i)out.put(static_cast<char>(std::uint32_t(x)>>(i*8)));};
    for(auto x:{v.modes.header.width,v.modes.header.height,v.modes.mb_width,v.modes.mb_height})put(x);
    for(const auto& q:v.quant)for(auto x:{q.y_dc,q.y_ac,q.y2_dc,q.y2_ac,q.uv_dc,q.uv_ac})put(x);
    for(std::size_t j=0;j<v.residuals.size();++j){
        const auto& res=v.residuals[j];const auto& q=v.quant[v.modes.macroblocks[j].segment];
        put(res.has_y2);
        for(unsigned i=0;i<25;++i){
            for(auto x:res.blocks[i])put(x);
            auto deq=cpv::vp8_dequantize(res.blocks[i],i==0?q.y2_dc:i<17?q.y_dc:q.uv_dc,i==0?q.y2_ac:i<17?q.y_ac:q.uv_ac);
            for(auto x:deq)put(x);
        }
    }
    if(!out)throw std::runtime_error("write");return 0;
}catch(const std::exception& ex){std::cerr<<ex.what()<<'\n';return 1;}}
