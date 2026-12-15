#include "avif_direct.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>

int main(int argc,char** argv){try{
    if(argc!=3)throw std::runtime_error("usage: avif_direct_probe INPUT OUTPUT_BGRA");
    const std::filesystem::path input(argv[1]),output(argv[2]);
    std::error_code ec;
    if(std::filesystem::equivalent(input,output,ec))throw std::runtime_error("output aliases input");
    std::ifstream in(input,std::ios::binary|std::ios::ate);
    if(!in)throw std::runtime_error("input open");
    const auto n=in.tellg();
    if(n<0||n>std::streamoff(256u*1024u*1024u))throw std::runtime_error("input budget");
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(n));in.seekg(0);
    if(!in.read(reinterpret_cast<char*>(bytes.data()),static_cast<std::streamsize>(bytes.size())))
        throw std::runtime_error("input read");
    in.close();
    // All parsing, admission and decoding must succeed before creating output.
    const auto image=cpv::decode_avif_direct_primary(bytes);
    std::ofstream out(output,std::ios::binary|std::ios::trunc);
    if(!out)throw std::runtime_error("output open");
    out.write(reinterpret_cast<const char*>(image.pixels.data()),static_cast<std::streamsize>(image.pixels.size()));
    out.close();if(!out)throw std::runtime_error("output write");
    std::cout<<"{\"width\":"<<image.width<<",\"height\":"<<image.height<<",\"bytes\":"<<image.pixels.size()<<"}\n";
    return 0;
}catch(const cpv::AvifUnsupported& e){std::cerr<<"UNSUPPORTED: "<<e.what()<<'\n';return 3;}
catch(const std::exception& e){std::cerr<<"INVALID/ERROR: "<<e.what()<<'\n';return 2;}}
