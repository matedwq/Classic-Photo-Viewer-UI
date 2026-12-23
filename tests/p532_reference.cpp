// Standalone offline calibration. Never auto-tune a score to the user's PC.
#include "benchmark_encode.hpp"
#include "benchmark_decode.hpp"
#include <iostream>
using namespace cpv::bench;
int main()try{
    for(unsigned i=0;i<cases.size();++i){
        auto& c=cases[i];
        auto input=encode::make(i);
        detail::Digest stream;
        stream.observe(input);
        std::cout<<"CPV_INPUT "<<i<<" "<<input.size()<<" "<<stream.value()<<std::endl;
        for(auto op:{c.frames>1?animation:photo,thumb}){
            if(op==thumb&&!c.thumbnail)continue;
            auto hash=detail::decode(input,c,op,{}).pixels.value();
            std::array<double,7> times{};
            for(auto& t:times){
                auto result=detail::decode(input,c,op,{});
                if(hash!=result.pixels.value())return 4;
                t=result.ms;
            }
            std::sort(times.begin(),times.end());
            std::cout<<"CPV_REFERENCE "<<i<<" "<<op<<" "<<times[3]<<" "<<hash<<std::endl;
        }
    }
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<std::endl;return 1;}
