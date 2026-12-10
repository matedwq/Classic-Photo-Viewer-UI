// Test-only independent libwebp decoder; never linked to CPV.
#include <webp/decode.h>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <vector>
#include <string_view>
struct Decoder {
    WebPDecoderConfig c{};
    Decoder(){if(!WebPInitDecoderConfig(&c))throw std::runtime_error("ABI");}
    ~Decoder(){WebPFreeDecBuffer(&c.output);}
};
int main(int argc,char** argv){try{
    const bool filtered=argc==4&&std::string_view(argv[3])=="--filtered";
    if(argc!=3&&!filtered)throw std::runtime_error("usage: oracle file.webp out.yuv [--filtered]");
    std::ifstream in(argv[1],std::ios::binary|std::ios::ate);if(!in)throw std::runtime_error("open");
    auto n=in.tellg();if(n<=0||n>std::streamoff(256u*1024u*1024u))throw std::runtime_error("size");
    std::vector<std::uint8_t> b(static_cast<std::size_t>(n));in.seekg(0);
    if(!in.read(reinterpret_cast<char*>(b.data()),static_cast<std::streamsize>(b.size())))throw std::runtime_error("read");
    Decoder d;d.c.options.bypass_filtering=filtered?0:1;d.c.options.no_fancy_upsampling=1;d.c.output.colorspace=MODE_YUV;
    if(WebPDecode(b.data(),b.size(),&d.c)!=VP8_STATUS_OK)throw std::runtime_error("reference decode");
    const unsigned w=d.c.output.width,h=d.c.output.height,cw=(w+1)/2,ch=(h+1)/2;
    const auto& yuv=d.c.output.u.YUVA;
    std::ofstream out(argv[2],std::ios::binary|std::ios::trunc);
    for(auto v:{w,h})for(unsigned k=0;k<4;++k)out.put(static_cast<char>(v>>(8*k)));
    auto write=[&](const std::uint8_t* p,int stride,unsigned width,unsigned height){
        for(unsigned y=0;y<height;++y)out.write(reinterpret_cast<const char*>(p+std::size_t(y)*stride),width);
    };
    write(yuv.y,yuv.y_stride,w,h);write(yuv.u,yuv.u_stride,cw,ch);write(yuv.v,yuv.v_stride,cw,ch);
    if(!out)throw std::runtime_error("write");return 0;
}catch(const std::exception& ex){std::cerr<<ex.what()<<'\n';return 1;}}
