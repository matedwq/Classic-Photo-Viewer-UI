// Qualification only. One new process per photo. Keep verification outside
// the measured interval, including the write of the full display raster.
#include "media.hpp"
#include <chrono>
#include <fstream>
#include <iostream>
#include <sys/resource.h>
int main(int argc,char** argv){
    if(argc!=3)return 1;
    using Clock=std::chrono::steady_clock;
    std::filesystem::path path(argv[1]);
    auto begin=Clock::now();
    cpv::mac::Media media{path};
    auto& im=media.frame();
    const double ms=std::chrono::duration<double,std::milli>(Clock::now()-begin).count();
    rusage usage{};
    if(getrusage(RUSAGE_SELF,&usage)||!im.width||!im.height||
       im.pixels.size()!=std::size_t(im.width)*im.height*4)return 2;
    std::ofstream out(argv[2],std::ios::binary);
    out.write(reinterpret_cast<const char*>(im.pixels.data()),im.pixels.size());
    out.close();
    if(!out)return 3;
    std::cout<<im.width<<' '<<im.height<<' '<<ms<<' '<<usage.ru_maxrss<<'\n';
}
