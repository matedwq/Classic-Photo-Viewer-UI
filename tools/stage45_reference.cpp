// One-off measurement for freezing the CPV-3 profile. The release benchmark
// itself never derives expected fingerprints from its own output.
#include "benchmark_decode.hpp"
#include "benchmark_v3.hpp"
#include <iostream>
int main() {
    using namespace cpv::bench;
    for(unsigned i=0;i<v3::tests.size();++i)try{
        auto b=v3::prepare(i,{});
        detail::Digest stream;stream.observe(b);
        auto expected=v3::execute(b,i,{}).pixels.value();
        std::array<double,7> samples;
        for(auto& ms:samples){
            auto t=v3::execute(b,i,{});
            if(t.pixels.value()!=expected)return 1;
            ms=t.ms;
        }
        std::sort(samples.begin(),samples.end());
        std::cout<<i<<" "<<samples[3]<<" "<<b.size()<<" "<<stream.value()<<" "<<expected<<std::endl;
    }catch(const std::exception& e){std::cerr<<i<<" "<<e.what()<<std::endl;}
}
