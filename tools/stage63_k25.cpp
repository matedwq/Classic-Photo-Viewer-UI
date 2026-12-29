// Use the Quick Look entry point in a fresh process, then repeat the
// identical request. Do not include hashing or file writes in the interval.
#include "media.hpp"
#include <chrono>
#include <iostream>
int main(int argc,char** argv)try{
    using Clock=std::chrono::steady_clock;
    if(argc!=2)return 2;
    const std::filesystem::path path(argv[1]);
    std::vector<std::uint8_t> first;
    for(unsigned n=0;n<8;++n){
        auto start=Clock::now();
        auto image=cpv::mac::thumbnail(path,256);
        auto ns=std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-start).count();
        if(!image.width||image.width!=256||image.pixels.size()!=4ull*image.width*image.height)return 3;
        if(!n)first=image.pixels;
        if(image.pixels!=first)return 4;
        std::cout<<ns<<' ';
    }
    cpv::ScopedDecodePolicy scalar({true,true});
    auto source=cpv::mac::read_file(path);
    auto uncached=cpv::decode_thumbnail(source,256);
    if(uncached.bitmap.pixels!=first)return 5;
    std::uint64_t digest{};
    for(auto value:first)digest=digest*131+value;
    std::cout<<digest<<'\n';
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
