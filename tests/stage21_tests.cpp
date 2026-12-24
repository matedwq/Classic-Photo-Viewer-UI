// Numeric tests independent of display hardware.
#include "color_precision.hpp"
#include "heif_icc.hpp"
#include "professional_internal.hpp"
#include <iostream>
#include <stdexcept>
using Bytes=std::vector<std::uint8_t>;
namespace {
void check(bool v){if(!v)throw std::runtime_error("Color precision mismatch");}
void split_profile(){
    Bytes data{255,216};
    auto part=[&](unsigned index,unsigned c){
        data.insert(data.end(),{255,226,0,17});
        for(char ch:"ICC_PROFILE")data.push_back(std::uint8_t(ch));
        data.push_back(std::uint8_t(index));data.push_back(2);data.push_back(std::uint8_t(c));
    };
    part(2,75);
    check(cpv::jpeg_profile(data).empty());
    part(1,50);
    check(cpv::jpeg_profile(data)==Bytes({50,75}));
    part(1,99);
    check(cpv::jpeg_profile(data).empty());
    data.resize(2);
    data.insert(data.end(),{255,218,0,2});
    part(1,10);part(2,20);
    check(cpv::jpeg_profile(data).empty());
}
}
int main()try{
    using namespace cpv::color;
    for(unsigned h=0;h<65536;++h){
        const auto f=halfValue(h);
        if((h&0x7c00)==0x7c00)check(f==0);
        else check(toHalf(f)==h);
    }
    check(scRGB(-1)==0xbc00&&scRGB(1)==0x3c00);
    check(scRGB(0x1p-25f)==0&&scRGB(3*0x1p-25f)==2);
    check(scRGB(1+0x1p-11f)==0x3c00&&scRGB(1+3*0x1p-11f)==0x3c02);
    check(scRGB(INFINITY)==0&&scRGB(NAN)==0);
    check(gainWeight(1,0,4)==0&&gainWeight(4,0,4)==.5f);
    check(gainWeight(2,1,3)==0&&gainWeight(4,1,3)==.5f&&gainWeight(16,1,3)==1);
    check(gainWeight(0,1,3)==1);
    cpv::Image im{1,1,Bytes(4)};
    std::vector<float> linear;
    cpv::pro::Display d(im,{0,1,false,&linear});
    d.store(im.pixels.data(),-1.5f,.25f,15.5f,.5f);
    check(linear==std::vector<float>({-1.5f,.25f,15.5f,.5f}));
    check(im.pixels[2]==0&&im.pixels[0]==255&&im.pixels[3]==128);
    split_profile();
    std::cout<<"All binary16 codes, extended linear RGB, display weights and split ICC chunks passed\n";
}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
