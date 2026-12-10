#include "webp_canvas.hpp"
#include <fstream>
#include <iostream>
#include <stdexcept>
int main(int argc,char** argv){try{
    if(argc!=3)throw std::runtime_error("usage: canvas_probe input.webp output.bin");
    std::ifstream in(argv[1],std::ios::binary|std::ios::ate);
    if(!in)throw std::runtime_error("open");
    const auto n=in.tellg();
    if(n<0||n>std::streamoff(256u*1024u*1024u))throw std::runtime_error("size");
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(n));in.seekg(0);
    if(!bytes.empty()&&!in.read(reinterpret_cast<char*>(bytes.data()),static_cast<std::streamsize>(bytes.size())))
        throw std::runtime_error("read");
    const auto anim=cpv::decode_webp_animation(bytes);
    std::ofstream out(argv[2],std::ios::binary|std::ios::trunc);
    auto u32=[&](std::uint32_t v){for(unsigned k=0;k<4;++k)out.put(static_cast<char>(v>>(8*k)));};
    u32(anim.width);u32(anim.height);u32(anim.loop_count);u32(static_cast<std::uint32_t>(anim.frames.size()));
    for(auto v:anim.background_bgra)out.put(static_cast<char>(v));
    cpv::WebpCanvas canvas(anim.width,anim.height);
    std::uint64_t elapsed=0;
    for(const auto& f:anim.frames){
        elapsed+=f.duration_ms;
        // 64-bit time avoids overflow on long legal sequences.
        u32(static_cast<std::uint32_t>(elapsed));u32(static_cast<std::uint32_t>(elapsed>>32));
        const auto& im=canvas.show(f);
        out.write(reinterpret_cast<const char*>(im.pixels.data()),static_cast<std::streamsize>(im.pixels.size()));
    }
    if(!out)throw std::runtime_error("write");return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
