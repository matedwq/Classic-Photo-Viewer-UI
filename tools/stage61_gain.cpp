// In-memory end-to-end Ultra HDR comparison outside the CPV benchmark.
// Generate textured base and gain JPEGs once. Include both JPEG decodes,
// reconstruction, exposure and both output surfaces in every timed trial.
#include "benchmark_encode.hpp"
#include "professional.hpp"
#include "decode_policy.hpp"
#include "../tests/stage40_patterns.hpp"
#include <chrono>
#include <iostream>
#include <cstring>

namespace {
using patterns::Bytes;
using patterns::check;
Bytes compose(int divisor){
    using namespace cpv::bench;
    Bytes data=patterns::gain(8);
    // Preserve only the MPF parameters and the HDR XMP marker.
    const auto offset=10+256*data.at(58)+data.at(59);
    check(data.at(offset)==255&&data.at(offset+1)==216&&data.at(offset+3)==225,"MPF fixture");
    const auto end=offset+4+256*data.at(offset+4)+data.at(offset+5);
    Bytes layer(data.begin()+offset,data.begin()+end);
    data.resize(64);
    auto base=encode::jpeg({1280,960,Scene::landscape,{}},false);
    auto map=encode::jpeg({1280/divisor,960/divisor,Scene::city,{}},false);
    data.insert(data.end(),base.begin()+2,base.end());
    layer.insert(layer.end(),map.begin()+2,map.end());
    patterns::set(data,52,unsigned(layer.size()));
    patterns::set(data,56,unsigned(data.size()-10));
    data.insert(data.end(),layer.begin(),layer.end());
    check(cpv::hdr_signature(data),"gain metadata");
    return data;
}
void test(int divisor){
    using namespace cpv;
    auto data=compose(divisor);
    std::vector<float> reference,linear;
    Image scalar;
    {
        ScopedDecodePolicy policy({true,true});
        scalar=decode_hdr(data,{0,1,false,&reference,4});
    }
    for(int i=-1;i<9;++i){
        auto start=std::chrono::steady_clock::now();
        auto im=decode_hdr(data,{0,1,false,&linear,4});
        auto ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
        check(im.width==1280&&im.height==960&&im.pixels==scalar.pixels,"display parity");
        check(linear.size()==im.pixels.size()&&linear.size()==reference.size()&&
              !std::memcmp(linear.data(),reference.data(),linear.size()*sizeof(float)),"linear parity");
        if(i>=0)std::cout<<divisor<<" "<<i<<" "<<ms<<"\n";
        if(i==0){
            std::uint64_t h=14695981039346656037ull;
            for(auto v:im.pixels)h=(h^v)*1099511628211ull;
            for(auto v:linear)h=(h^std::bit_cast<unsigned>(v))*1099511628211ull;
            std::cerr<<divisor<<" "<<h<<"\n";
        }
    }
}
}
int main()try{
    test(1);test(4);
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
