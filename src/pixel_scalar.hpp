#pragma once
#include "pixel_ops.hpp"
namespace cpv::pixel_ops {
inline void scalar(const std::uint8_t* s,std::uint8_t* d,std::size_t n,Op op) noexcept{
    const unsigned bg[]={249,243,238};
    for(;n;--n,s+=4,d+=4){
        if(op==Op::swap_rb){
            auto r=s[0];d[0]=s[2];d[1]=s[1];d[2]=r;d[3]=s[3];continue;
        }
        unsigned a=s[3];
        for(unsigned j=0;j<3;++j)
            d[j]=std::uint8_t((s[j]*a+(op==Op::white_canvas?bg[j]*(255-a):0)+127)/255);
        d[3]=op==Op::premultiply?std::uint8_t(a):255;
    }
}
}
