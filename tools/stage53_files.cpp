// Qualification only. The driver starts a new process per file and variant.
// Read through the same file, Media and Quick Look interfaces as the desktop.
#include "media.hpp"
#include "png.hpp"
#include <chrono>
#include <iostream>
#include <sys/resource.h>
int main(int argc,char** argv)try{
    if(argc!=2)return 2;
    using Clock=std::chrono::steady_clock;
    using Ms=std::chrono::duration<double,std::milli>;
    auto start=Clock::now();
    cpv::mac::Media photo{std::filesystem::path(argv[1])};
    auto open=Ms(Clock::now()-start).count();
    auto& im=photo.frame();
    if(!im.width||!im.height||im.pixels.empty())return 3;
    auto digest=cpv::image_crc32(im.pixels);
    start=Clock::now();
    auto a=cpv::mac::thumbnail(argv[1],256);
    auto first=Ms(Clock::now()-start).count();
    start=Clock::now();
    auto b=cpv::mac::thumbnail(argv[1],256);
    auto again=Ms(Clock::now()-start).count();
    if(!a.width||!a.height||a.pixels.empty()||a.pixels!=b.pixels||a.width!=b.width||
       a.height!=b.height||a.has_alpha!=b.has_alpha)return 4;
    rusage usage{};
    if(getrusage(RUSAGE_SELF,&usage))return 5;
    std::cout<<argv[1]<<' '<<im.width<<' '<<im.height<<' '<<digest<<' '<<a.width<<' '<<a.height
             <<' '<<a.has_alpha<<' '<<cpv::image_crc32(a.pixels)<<' '<<open<<' '<<first<<' '<<again
             <<' '<<usage.ru_maxrss<<'\n';
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
