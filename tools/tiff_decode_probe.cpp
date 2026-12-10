#include "tiff.hpp"
#include "image_decode.hpp"
#include <string_view>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
int main(int argc,char** argv){try{
    const bool dispatch=argc==4&&std::string_view(argv[3])=="--dispatch";
    if(argc!=3&&!dispatch)throw std::runtime_error("usage: tiff_decode_probe input.tif output.bgra [--dispatch]");
    std::ifstream in(std::filesystem::path(argv[1]),std::ios::binary|std::ios::ate);
    if(!in)throw std::runtime_error("input");
    auto size=in.tellg();if(size<0||size>std::streamoff(256u*1024u*1024u))throw std::runtime_error("input size");
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(size));in.seekg(0);
    if(!in)throw std::runtime_error("seek");
    // Empty inputs must exercise the decoder itself, not the probe I/O guard.
    if(!bytes.empty()&&!in.read(reinterpret_cast<char*>(bytes.data()),static_cast<std::streamsize>(bytes.size())))throw std::runtime_error("read");
    auto im=dispatch?cpv::decode_image(bytes):cpv::decode_tiff(bytes);
    std::ofstream out(std::filesystem::path(argv[2]),std::ios::binary|std::ios::trunc);
    for(auto n:{im.width,im.height})for(unsigned k=0;k<4;++k)out.put(static_cast<char>(n>>(8*k)));
    out.write(reinterpret_cast<const char*>(im.pixels.data()),static_cast<std::streamsize>(im.pixels.size()));
    if(!out)throw std::runtime_error("write");return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
