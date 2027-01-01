// Offline codec comparison. The test driver checks the input hash before
// launch and alternates release order. Exclude disk IO and pixel comparison.
#include "decode_policy.hpp"
#include "jpeg.hpp"
#include "png.hpp"
#include "thumbnail_decode.hpp"
#include <chrono>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <vector>

using Clock=std::chrono::steady_clock;
template<class T> void record(const T& image,Clock::duration elapsed){
    if(!image.width||!image.height||image.pixels.size()!=4ull*image.width*image.height)
        throw std::runtime_error("Bad frame geometry");
    std::uint64_t hash=0;
    for(auto v:image.pixels)hash=hash*131+v;
    std::cout<<' '<<image.width<<' '<<image.height<<' '<<hash<<' '
             <<std::chrono::duration<double,std::milli>(elapsed).count();
}
int main(int argc,char** argv)try{
    using namespace cpv;
    if(argc!=2&&argc!=3)return 1;
    std::ifstream f(argv[1],std::ios::binary);
    if(!f)return 1;
    std::vector<std::uint8_t> data{std::istreambuf_iterator<char>(f),{}};
    const bool scalar=argc==3;
    ScopedDecodePolicy policy({scalar,scalar});
    std::cout<<std::setprecision(15);
    const bool jpeg=!has_png_signature(data);
    auto time=Clock::now();
    auto im=jpeg?decode_jpeg(data):decode_png(data);
    record(im,Clock::now()-time);
    time=Clock::now();
    auto thumb=decode_thumbnail(data,256);
    record(thumb.bitmap,Clock::now()-time);
    std::cout<<'\n';
    return 0;
}catch(const std::exception& e){
    std::cerr<<e.what()<<'\n';
    return 2;
}
