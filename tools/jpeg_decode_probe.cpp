// Test-only executable: native JPEG -> raw BGRA with explicit LE dimensions.
#include "jpeg.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string_view>
int main(int argc,char** argv){try{
    const bool display=argc==4&&std::string_view(argv[3])=="--display";
    if(argc!=3&&!display)throw std::runtime_error("usage: jpeg_decode_probe source.jpg output.bgra [--display]");
    std::ifstream in(std::filesystem::path(argv[1]),std::ios::binary|std::ios::ate);
    if(!in)throw std::runtime_error("open JPEG");
    auto length=in.tellg();if(length<=0||length>std::streamoff(256u*1024u*1024u))throw std::runtime_error("input size");
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(length));
    in.seekg(0);if(!in.read(reinterpret_cast<char*>(bytes.data()),static_cast<std::streamsize>(bytes.size())))throw std::runtime_error("input read");
    auto decoded=display?cpv::decode_jpeg_for_display(bytes):cpv::JpegDisplay{cpv::decode_jpeg(bytes)};
    if(decoded.partial)std::cout<<"Partial JPEG\n";
    const auto& image=decoded.image;
    std::ofstream out(std::filesystem::path(argv[2]),std::ios::binary|std::ios::trunc);
    if(!out)throw std::runtime_error("open output");
    for(auto n:{image.width,image.height})for(unsigned i=0;i<4;++i)out.put(static_cast<char>(n>>(8*i)));
    out.write(reinterpret_cast<const char*>(image.pixels.data()),static_cast<std::streamsize>(image.pixels.size()));
    if(!out)throw std::runtime_error("output write");
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
