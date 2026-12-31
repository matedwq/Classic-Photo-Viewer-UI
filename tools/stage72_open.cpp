// Time the macOS viewer from file open through selection of the first image.
// Generation, input validation and pixel comparison stay outside the timer.
#include "media.hpp"
#include "benchmark_encode.hpp"
#include "benchmark_decode.hpp"
#include <fstream>
#include <iostream>
#include <iomanip>

int main(int argc,char** argv)try{
    using namespace cpv;
    if(argc==3){
        auto data=bench::encode::make(unsigned(std::stoul(argv[1])));
        std::ofstream out(argv[2],std::ios::binary);
        out.write(reinterpret_cast<const char*>(data.data()),std::streamsize(data.size()));
        out.close();
        return out?0:1;
    }
    std::cout<<std::setprecision(15);
    std::string path;
    while(std::getline(std::cin,path)){
        auto start=bench::detail::now();
        mac::Media frame{path};
        auto& im=frame.frame();
        auto ms=bench::detail::now()-start;
        if(!im.width||!im.height||im.pixels.size()!=4ull*im.width*im.height||frame.partial)return 2;
        bench::detail::Digest d;
        d.observe(im.pixels);
        std::cout<<im.width<<' '<<im.height<<' '<<frame.preview<<' '<<d.value()<<' '<<ms<<std::endl;
    }
    return 0;
}catch(const std::exception& e){
    std::cerr<<e.what()<<'\n';
    return 3;
}
