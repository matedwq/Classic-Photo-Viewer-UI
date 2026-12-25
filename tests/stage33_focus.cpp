// Targeted measurements of the CPV-2 workloads, with per-run fingerprints.
// Generation, warm-up and pixel verification are excluded from decoder time.
#include "benchmark_decode.hpp"
#include "benchmark_encode.hpp"
#include <iostream>

int main(){
    using namespace cpv::bench;
    for(unsigned i:{4,7,13,14,15}){
        const auto data=encode::make(i);
        auto trial=[&]{return detail::decode(data,cases[i],i<13?thumb:animation,{});};
        const auto reference=trial().pixels.value();
        std::array<double,9> times{};
        for(auto& t:times){
            auto result=trial();
            if(result.pixels.value()!=reference)return 2;
            t=result.ms;
        }
        std::ranges::sort(times);
        std::cout<<i<<" "<<reference<<" "<<times[4]<<" "<<times[8]<<std::endl;
    }
}
