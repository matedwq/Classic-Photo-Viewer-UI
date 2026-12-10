// Test-only reference animation decoder. Never linked into production.
#include <webp/demux.h>
#include <webp/decode.h>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <vector>
int main(int argc,char** argv){try{
    if(argc!=3)throw std::runtime_error("usage: oracle input.webp output.bin");
    std::ifstream in(argv[1],std::ios::binary|std::ios::ate);
    if(!in)throw std::runtime_error("open");
    const auto n=in.tellg();if(n<0||n>std::streamoff(256u*1024u*1024u))throw std::runtime_error("size");
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(n));in.seekg(0);
    if(!in.read(reinterpret_cast<char*>(bytes.data()),static_cast<std::streamsize>(bytes.size())))throw std::runtime_error("read");
    WebPData data{bytes.data(),bytes.size()};
    WebPAnimDecoderOptions options;
    if(!WebPAnimDecoderOptionsInit(&options))throw std::runtime_error("demux ABI");
    options.color_mode=MODE_BGRA;
    std::unique_ptr<WebPAnimDecoder,decltype(&WebPAnimDecoderDelete)> dec(WebPAnimDecoderNew(&data,&options),WebPAnimDecoderDelete);
    if(!dec)throw std::runtime_error("reference decoder");
    WebPAnimInfo info{};if(!WebPAnimDecoderGetInfo(dec.get(),&info))throw std::runtime_error("info");
    std::ofstream out(argv[2],std::ios::binary|std::ios::trunc);
    auto u32=[&](std::uint32_t v){for(unsigned k=0;k<4;++k)out.put(static_cast<char>(v>>(8*k)));};
    u32(info.canvas_width);u32(info.canvas_height);u32(info.loop_count);u32(info.frame_count);
    u32(info.bgcolor);
    unsigned count=0;
    while(WebPAnimDecoderHasMoreFrames(dec.get())){
        std::uint8_t* p=nullptr;int timestamp=0;
        if(!WebPAnimDecoderGetNext(dec.get(),&p,&timestamp)||timestamp<0||!p)throw std::runtime_error("reference frame");
        u32(static_cast<std::uint32_t>(timestamp));u32(0);
        out.write(reinterpret_cast<const char*>(p),static_cast<std::streamsize>(std::size_t(info.canvas_width)*info.canvas_height*4));
        ++count;
    }
    if(!out||count!=info.frame_count)throw std::runtime_error("reference count/write");
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
