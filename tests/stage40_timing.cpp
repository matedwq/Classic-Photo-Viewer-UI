// Separate from the shipped CPV-2 suite. Run against both codec revisions.
#include "stage40_patterns.hpp"
#include "heif_icc.hpp"
#include "professional.hpp"
#include "deflate.hpp"
#include <algorithm>
#include <bit>
#include <chrono>
#include <iostream>

namespace {
using namespace patterns;
using namespace cpv;
constexpr unsigned side=1024;
void chunk(Bytes& b,std::string_view name,const Bytes& payload){
    put(b,unsigned(payload.size()));auto p=b.size();
    append(b,name);b.insert(b.end(),payload.begin(),payload.end());
    unsigned crc=~0u;
    for(auto n=p;n<b.size();++n){
        crc^=b[n];for(unsigned i=0;i<8;++i)crc=(crc>>1)^((crc&1)?0xedb88320u:0);
    }
    put(b,~crc);
}
Bytes png(const Bytes& profile){
    Bytes b{137,80,78,71,13,10,26,10},h,raw,tag{'P','3',0,0};
    put(h,side);put(h,side);h.insert(h.end(),{8,2,0,0,0});chunk(b,"IHDR",h);
    auto bytes=deflate::encode_zlib(profile);tag.insert(tag.end(),bytes.begin(),bytes.end());
    chunk(b,"iCCP",tag);
    for(unsigned y=0;y<side;++y){
        raw.push_back(0);
        for(unsigned x=0;x<side;++x){
            raw.push_back(std::uint8_t(x));raw.push_back(std::uint8_t(y));raw.push_back(std::uint8_t((x+y)/4));
        }
    }
    chunk(b,"IDAT",deflate::encode_zlib(raw,4));chunk(b,"IEND",{});return b;
}
void run(const char* name,const Bytes& input){
    using Clock=std::chrono::steady_clock;
    std::vector<float> linear;
    std::array<double,9> elapsed;
    for(int i=-1;i<9;++i){
        auto begin=Clock::now();
        auto im=decode_hdr(input,{0,1,false,&linear,4});
        auto ms=std::chrono::duration<double,std::milli>(Clock::now()-begin).count();
        check(im.width==side&&linear.size()==side*side*4,"timing geometry");
        if(i>=0)elapsed[i]=ms;
        if(i==0){
            std::uint64_t h=14695981039346656037ull;
            for(auto v:im.pixels)h=(h^v)*1099511628211ull;
            for(auto v:linear)h=(h^std::bit_cast<unsigned>(v))*1099511628211ull;
            std::cout<<name<<" "<<h<<" ";
        }
    }
    std::sort(elapsed.begin(),elapsed.end());
    std::cout<<elapsed[4]<<"\n";
}
}
int main(){
    run("gain",gain(side));
    run("png",png(matrix(0)));
}
