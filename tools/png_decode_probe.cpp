// Test-only raw BGRA probe, no third-party dependencies.
#include "png.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
int main(int argc,char** argv){try{
    if(argc!=3)throw std::runtime_error("usage: png_decode_probe source.png output.bgra");
    std::ifstream in(std::filesystem::path(argv[1]),std::ios::binary|std::ios::ate);
    if(!in)throw std::runtime_error("input open");
    auto size=in.tellg();if(size<=0||size>std::streamoff(64u*1024u*1024u))throw std::runtime_error("input limit");
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(size));
    in.seekg(0);if(!in.read(reinterpret_cast<char*>(bytes.data()),static_cast<std::streamsize>(bytes.size())))throw std::runtime_error("input read");
    auto im=cpv::decode_png(bytes);
    std::ofstream out(std::filesystem::path(argv[2]),std::ios::binary|std::ios::trunc);
    for(auto n:{im.width,im.height})for(unsigned i=0;i<4;++i)out.put(static_cast<char>(n>>(8*i)));
    out.write(reinterpret_cast<const char*>(im.pixels.data()),static_cast<std::streamsize>(im.pixels.size()));
    if(!out)throw std::runtime_error("output write");return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
