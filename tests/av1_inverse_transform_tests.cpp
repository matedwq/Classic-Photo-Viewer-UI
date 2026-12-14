#include "av1_inverse_transform.hpp"
#include <algorithm>
#include <iostream>
#include <stdexcept>
#include <source_location>
#include <string>
namespace {
using namespace cpv;
using Block=std::array<std::int32_t,16>;
void check(bool v,const std::source_location loc=std::source_location::current()){
    if(!v)throw std::runtime_error("AV1 inverse transform mismatch at line "+std::to_string(loc.line()));
}
template<class F>void reject(F f){bool caught=false;try{f();}catch(const std::runtime_error&){caught=true;}check(caught);}
Block input(unsigned depth,unsigned t,unsigned k,bool loss){
    Block a{};const auto lim=std::int32_t{1}<<(depth+7);
    for(unsigned i=0;i<16;++i){
        if(k==0)continue;
        if(k<=32){if(i==(k-1)%16)a[i]=(k<=16?257:-257)*(loss?4:1);continue;}
        if(k==33){a[i]=loss?4:lim-1;continue;}
        if(k==34){a[i]=loss?-4:-lim;continue;}
        if(k<40){a[i]=((i+k)%2?1:-1)*(loss?4:lim-1);continue;}
        const auto v=static_cast<std::int32_t>((k*7919+i*104729+t*257+depth*31)%2049)-1024;
        a[i]=loss?4*(v%32):v;
    }
    return a;
}
void vectors(){
    // Independent scalar spec model, direct ADST matrix, separate DCT
    // rotations, signed floor rounding and explicit 2D transpose.
    constexpr std::array<std::uint32_t,3> expected{730012750u,3165858520u,2988295760u};
    for(unsigned depth:{8u,10u,12u}){
        std::uint32_t h=2166136261u;
        for(unsigned t=0;t<=16;++t)for(unsigned k=0;k<256;++k){
            const bool loss=t==16;
            const auto a=input(depth,t,k,loss);
            const auto r=av1_inverse_transform4(depth,0,loss?0:t,loss,a);
            for(auto x:r)h=(h^static_cast<std::uint32_t>(x))*16777619u;
        }
        if(h!=expected[(depth-8)/2])
            throw std::runtime_error("AV1 inverse hash depth "+std::to_string(depth)+": "+std::to_string(h));
    }
}
void boundaries(){
    Block a{};a[0]=128;
    auto r=av1_inverse_transform4(8,0,0,false,a);
    check(std::all_of(r.begin(),r.end(),[](auto x){return x==4;}));
    a[0]=-128;r=av1_inverse_transform4(8,0,0,false,a);
    check(std::all_of(r.begin(),r.end(),[](auto x){return x==-4;}));
    a[0]=64;r=av1_inverse_transform4(8,0,0,true,a);
    check(std::all_of(r.begin(),r.end(),[](auto x){return x==4;}));
    a[0]=128;a[1]=-33;a[6]=91;
    const auto n=av1_inverse_transform4(10,0,3,false,a);
    const auto h=av1_inverse_transform4(10,0,7,false,a);
    const auto v=av1_inverse_transform4(10,0,8,false,a);
    const auto b=av1_inverse_transform4(10,0,6,false,a);
    for(unsigned y=0;y<4;++y)for(unsigned x=0;x<4;++x){
        check(h[4*y+x]==n[4*y+3-x]);
        check(v[4*y+x]==n[4*(3-y)+x]);
        check(b[4*y+x]==n[4*(3-y)+3-x]);
    }
    reject([&]{(void)av1_inverse_transform4(9,0,0,false,a);});
    reject([&]{(void)av1_inverse_transform4(8,1,0,false,a);});
    reject([&]{(void)av1_inverse_transform4(8,0,16,false,a);});
    reject([&]{(void)av1_inverse_transform4(8,0,1,true,a);});
    reject([&]{(void)av1_inverse_transform4(8,0,0,false,std::span<const std::int32_t>(a).first(15));});
    a[0]=32768;reject([&]{(void)av1_inverse_transform4(8,0,0,false,a);});
    a[0]=-32769;reject([&]{(void)av1_inverse_transform4(8,0,0,false,a);});
}
}
int main(){try{vectors();boundaries();
    std::cout<<"AV1 inverse 4x4: 16 types + lossless WHT, 3 depths, 13056 blocks, 208896 residual samples PASS\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
