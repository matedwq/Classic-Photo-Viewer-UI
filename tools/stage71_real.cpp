// Public corpus worker. Use the regular decoder timers, which exclude
// file I/O, command processing and output verification.
#include "benchmark_decode.hpp"
#include <fstream>
#include <iomanip>
#include <iostream>
#include <iterator>

int main(int argc,char** argv)try{
    using namespace cpv::bench;
    if(argc!=2)return 2;
    std::ifstream in(argv[1],std::ios::binary);
    std::vector<std::uint8_t> data(std::istreambuf_iterator<char>(in),{});
    if(!in||data.empty()||data.size()>(16u<<20))return 3;
    Case c{};
    unsigned task;
    std::cout<<std::setprecision(15);
    while(std::cin>>c.format>>c.w>>c.h>>c.frames>>task){
        if(c.format<7||c.format>9||!c.w||!c.h||c.w>512||c.h>512||
           c.frames<2||c.frames>120||(task!=thumb&&task!=animation))return 4;
        auto result=detail::decode(data,c,Task(task),{});
        std::cout<<result.pixels.value()<<" "<<result.ms<<std::endl;
    }
    return 0;
}catch(const std::exception& e){
    std::cerr<<e.what()<<'\n';
    return 1;
}
