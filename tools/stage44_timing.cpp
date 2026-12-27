#include "thumbnail_decode.hpp"
#include "image_decode.hpp"
#include <ctime>
#include <iostream>
#include <algorithm>
#include <vector>
#include <iterator>
#include <cstdint>
static double now(){
    timespec v;
    if(clock_gettime(CLOCK_PROCESS_CPUTIME_ID,&v))std::abort();
    return v.tv_sec*1e6+v.tv_nsec/1e3;
}
int main(int argc,char** argv)try{
    std::vector<uint8_t> b(std::istreambuf_iterator<char>(std::cin),{});
    unsigned iters=argc==2?std::stoi(argv[1]):3;
    for (unsigned edge:{0,256}){
        std::vector<double> times;
        for(unsigned i=0;i<=iters;++i){
            auto start=now();
            auto pixels=edge?cpv::decode_thumbnail(b,edge).bitmap.pixels:cpv::decode_image(b).pixels;
            auto elapsed=now()-start;
            if(pixels.empty())return 3;
            if(i)times.push_back(elapsed);
        }
        std::ranges::sort(times);
        std::cout<<times[iters/2]<<" ";
    }
    return 0;
}catch(const std::exception&e){std::cerr<<e.what();return 1;}
