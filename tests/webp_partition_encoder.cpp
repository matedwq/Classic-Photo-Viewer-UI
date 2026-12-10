// Test-only independent libwebp encoder. Never linked into CPV targets.
#include <webp/encode.h>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>
struct Picture {
    WebPPicture p{};
    Picture(){if(!WebPPictureInit(&p))throw std::runtime_error("WebPPicture ABI");}
    ~Picture(){WebPPictureFree(&p);}
};
struct Memory {
    WebPMemoryWriter m{};
    Memory(){WebPMemoryWriterInit(&m);}
    ~Memory(){WebPMemoryWriterClear(&m);}
};
int main(int argc,char** argv){try{
    if(argc!=6)throw std::runtime_error("usage: encoder width height profile input.bgra output.webp");
    const int w=std::stoi(argv[1]),h=std::stoi(argv[2]),preset=std::stoi(argv[3]);
    if(w<1||h<1||w>4096||h>4096||preset<1||preset>3)throw std::runtime_error("fixture dimensions/preset");
    std::vector<std::uint8_t> bgra(std::size_t(w)*h*4);
    std::ifstream in(argv[4],std::ios::binary);
    if(!in.read(reinterpret_cast<char*>(bgra.data()),static_cast<std::streamsize>(bgra.size()))||in.peek()!=EOF)
        throw std::runtime_error("fixture input length");
    WebPConfig config{};
    if(!WebPConfigInit(&config))throw std::runtime_error("WebPConfig ABI");
    struct Profile {float quality;int method,segments,filter_type,filter_strength,sharpness,partitions;};
    constexpr Profile profiles[]={{15,0,1,0,0,0,0},{37,3,4,0,55,2,1},
        {73,4,4,1,45,5,2},{94,6,2,1,90,7,3}};
    const auto& f=profiles[preset];
    config.lossless=0;config.quality=f.quality;config.method=f.method;
    config.segments=f.segments;config.filter_type=f.filter_type;
    config.filter_strength=f.filter_strength;config.filter_sharpness=f.sharpness;
    config.partitions=preset;config.low_memory=1;config.autofilter=0;config.thread_level=0;
    if(!WebPValidateConfig(&config))throw std::runtime_error("encoder configuration");
    Picture pic;
    pic.p.width=w;pic.p.height=h;pic.p.use_argb=0;
    if(!WebPPictureImportBGRA(&pic.p,bgra.data(),w*4))throw std::runtime_error("import BGRA");
    Memory mem;pic.p.writer=WebPMemoryWrite;pic.p.custom_ptr=&mem.m;
    if(!WebPEncode(&config,&pic.p)||!mem.m.mem||!mem.m.size)
        throw std::runtime_error("encode error "+std::to_string(pic.p.error_code));
    std::ofstream out(argv[5],std::ios::binary|std::ios::trunc);
    out.write(reinterpret_cast<const char*>(mem.m.mem),static_cast<std::streamsize>(mem.m.size));
    if(!out)throw std::runtime_error("write");
    return 0;
}catch(const std::exception& ex){std::cerr<<ex.what()<<'\n';return 1;}}
