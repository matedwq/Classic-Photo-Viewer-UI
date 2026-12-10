#include "image_decode.hpp"
#include <algorithm>
#include <chrono>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#ifdef __linux__
#include <sys/resource.h>
#endif
int main(int argc,char** argv){try{
    if(argc!=2)throw std::runtime_error("usage: webp_benchmark input");
    std::ifstream in(argv[1],std::ios::binary|std::ios::ate);
    if(!in)throw std::runtime_error("open");
    const auto n=in.tellg();if(n<0||n>std::streamoff(256u*1024u*1024u))throw std::runtime_error("size");
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(n));in.seekg(0);
    if(!in.read(reinterpret_cast<char*>(bytes.data()),static_cast<std::streamsize>(bytes.size())))throw std::runtime_error("read");
    std::vector<double> times;std::uint64_t hash=0;unsigned w=0,h=0;
    for(unsigned i=0;i<3;++i){
        const auto start=std::chrono::steady_clock::now();
        auto im=cpv::decode_image(bytes);
        const auto stop=std::chrono::steady_clock::now();
        times.push_back(std::chrono::duration<double,std::milli>(stop-start).count());
        std::uint64_t v=14695981039346656037ull;
        for(auto c:im.pixels){v^=c;v*=1099511628211ull;}
        if(i&&(v!=hash||w!=im.width||h!=im.height))throw std::runtime_error("non-deterministic decode");
        w=im.width;h=im.height;hash=v;
    }
    std::sort(times.begin(),times.end());
    long rss=0;
#ifdef __linux__
    rusage usage{};if(getrusage(RUSAGE_SELF,&usage))throw std::runtime_error("getrusage");
    rss=usage.ru_maxrss; // Linux KiB, entire process high-water RSS
#endif
    std::cout<<w<<' '<<h<<' '<<times[1]<<' '<<rss<<' '<<hash<<'\n';
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
