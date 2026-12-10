#include "webp_playback.hpp"
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <utility>
int main(int argc,char** argv){try{
    if(argc!=3)throw std::runtime_error("usage: playback_probe input.webp output.bin");
    std::ifstream in(argv[1],std::ios::binary|std::ios::ate);
    if(!in)throw std::runtime_error("open");
    const auto n=in.tellg();
    if(n<0||n>std::streamoff(256u*1024u*1024u))throw std::runtime_error("size");
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(n));in.seekg(0);
    if(!bytes.empty()&&!in.read(reinterpret_cast<char*>(bytes.data()),static_cast<std::streamsize>(bytes.size())))
        throw std::runtime_error("read");
    auto a=cpv::decode_webp_animation(bytes);
    const unsigned w=a.width,h=a.height,count=static_cast<unsigned>(a.frames.size()),loops=a.loop_count;
    cpv::WebpPlayback p(std::move(a));
    std::ofstream out(argv[2],std::ios::binary|std::ios::trunc);
    auto u32=[&](std::uint32_t v){for(unsigned k=0;k<4;++k)out.put(static_cast<char>(v>>(8*k)));};
    u32(w);u32(h);u32(loops);u32(count);
    const unsigned max_frames=count*3;
    unsigned shown=0;
    do{
        u32(static_cast<unsigned>(p.index()));u32(p.delay_ms());
        u32(static_cast<unsigned>(p.completed_plays()));
        const auto& im=p.image();
        out.write(reinterpret_cast<const char*>(im.pixels.data()),static_cast<std::streamsize>(im.pixels.size()));
        ++shown;
        if(!p.advance())break;
    }while(shown<max_frames);
    u32(shown);u32(static_cast<unsigned>(p.index()));u32(static_cast<unsigned>(p.completed_plays()));u32(p.finished()?1:0);
    if(!out)throw std::runtime_error("write");return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
