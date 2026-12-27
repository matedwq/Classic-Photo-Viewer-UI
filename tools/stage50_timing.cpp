#include "benchmark_decode.hpp"
#include "benchmark_encode.hpp"
#include "benchmark_data.hpp"
#include "benchmark_reference.hpp"
#include "decode_policy.hpp"
#include <iostream>

// Diagnostic comparison outside the benchmark UI. Use the unmodified input,
// timing boundaries and reference digest. Order builds at the per-case level.
int main(int argc,char** argv)try{
    using namespace cpv::bench;
    if(argc!=2)return 2;
    const auto id=std::stoul(argv[1]);
    const bool thumbnail=id>=100;
    const auto i=thumbnail?id-100:id;
    if(i>=cases.size()||(thumbnail&&!cases[i].thumbnail))return 2;
    const auto data=encode::make(unsigned(i));
    if(data.size()!=sizes.at(i))throw std::runtime_error("encoded size mismatch");
    const auto& c=cases.at(i);
    const auto expected=detail::reference[i][thumbnail].digest;
    auto one=[&]{
        auto result=detail::decode(data,c,thumbnail?thumb:c.frames>1?animation:photo,{});
        if(result.pixels.value()!=expected||result.ms<=0)throw std::runtime_error("pixel or clock mismatch");
        return result.ms;
    };
    one();
    std::cout<<id<<" "<<expected;
    for(int j=0;j<7;++j)std::cout<<" "<<one();
    std::cout<<"\n";
}catch(const std::exception& ex){std::cerr<<ex.what()<<"\n";return 1;}
