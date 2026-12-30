// Paired individual 256-pixel thumbnail measurements. The CPV-2 data,
// timing boundaries and digest implementation are shared by both builds.
#include "benchmark_encode.hpp"
#include "benchmark_decode.hpp"
#include <iostream>
#include <iomanip>
int main()try{
    using namespace cpv::bench;
    std::cout<<std::fixed<<std::setprecision(6);
    for(unsigned key=0;key<cases.size();++key){
        auto c=cases[key];
        if(!c.thumbnail)continue;
        auto input=encode::make(key);
        for(unsigned pass=0;pass<6;++pass){
            auto r=detail::decode(input,c,thumb,{});
            std::cout<<key<<' '<<pass<<' '<<r.pixels.value()<<' '<<r.ms<<'\n';
        }
    }
}catch(const std::exception& e){
    std::cerr<<e.what()<<'\n';
    return 1;
}
