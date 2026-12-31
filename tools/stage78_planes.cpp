// Qualification helper. Supply an avcC payload and one file per HEIF sample.
// Write cropped, planar 8-bit YUV 4:2:0 to stdout for byte comparisons.
#include "avc.hpp"
#include <charconv>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string_view>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

namespace {
unsigned dimension(std::string_view text){
    unsigned value{};
    const auto end=text.data()+text.size();
    auto [p,ec]=std::from_chars(text.data(),end,value);
    if(p!=end||ec!=std::errc{}||!value||value>32768)
        throw std::runtime_error("Invalid display dimension");
    return value;
}
auto read_file(const char* name){
    std::ifstream in(name,std::ios::binary|std::ios::ate);
    auto length=in.tellg();
    if(!in||length<=0||length>(64<<20))throw std::runtime_error("Invalid sample size");
    std::vector<std::uint8_t> data(static_cast<std::size_t>(length));
    in.seekg(0);
    if(!in.read(reinterpret_cast<char*>(data.data()),std::streamsize(data.size())))
        throw std::runtime_error("Short read");
    return data;
}
}
int main(int argc,char** argv)try{
    if(argc<5){
        std::cerr<<"stage78_planes WIDTH HEIGHT avcC sample0 [sample1 ...]\n";
        return 2;
    }
#ifdef _WIN32
    if(_setmode(_fileno(stdout),_O_BINARY)==-1)return 3;
#endif
    const auto width=dimension(argv[1]),height=dimension(argv[2]);
    const auto config=read_file(argv[3]);
    cpv::AvcReference last;
    for(int i=4;i<argc;++i){
        auto frame=cpv::decode_avc_picture(&last,config,read_file(argv[i]),width,height,32u<<20);
        for(const auto& p:frame.planes){
            std::vector<std::uint8_t> bytes;
            bytes.reserve(p.samples.size());
            for(auto v:p.samples){
                if(v>255)throw std::runtime_error("Expected 8-bit output");
                bytes.push_back(static_cast<std::uint8_t>(v));
            }
            std::cout.write(reinterpret_cast<const char*>(bytes.data()),std::streamsize(bytes.size()));
        }
    }
    return std::cout.flush()?0:3;
}catch(const std::exception& e){
    std::cerr<<e.what()<<'\n';
    return 1;
}
