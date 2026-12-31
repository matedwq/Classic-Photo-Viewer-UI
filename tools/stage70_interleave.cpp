// Persistent timing worker for two separately built, unmodified codecs.
// The driver waits until both copies have generated the same input.
#include "benchmark_decode.hpp"
#include "benchmark_encode.hpp"
#include <iomanip>
#include <iostream>

int main() try {
    using namespace cpv::bench;
    unsigned key,kind;
    double clockSum=0;
    std::cout<<std::setprecision(15);
    while(std::cin>>key>>kind){
        if(key>=cases.size()||(kind!=photo&&kind!=thumb&&kind!=animation))return 2;
        const auto data=encode::make(key);
        detail::Digest input;
        input.observe(data);
        std::cout<<data.size()<<" "<<input.value()<<std::endl;
        unsigned run;
        while(std::cin>>run&&run){
            const auto r=detail::decode(data,cases[key],Task(kind),{});
            if(!(r.ms>0))return 3;
            clockSum+=r.ms;
            std::cout<<r.pixels.value()<<" "<<r.ms<<std::endl;
        }
    }
    return clockSum>0?0:4;
}catch(const std::exception& e){
    std::cerr<<e.what()<<'\n';
    return 1;
}
