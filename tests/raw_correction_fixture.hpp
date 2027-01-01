#pragma once
#include "artwork_test_zip.hpp"
#include "decode_policy.hpp"
#include "dng.hpp"
#include "image_decode.hpp"
#include "raw.hpp"
#include "scene.hpp"
#include "thumbnail_decode.hpp"
#include <array>
#include <bit>
#include <cmath>
#include <iostream>
#include <source_location>
#include <stdexcept>

namespace {
using namespace cpv;
void check(bool ok,std::source_location loc=std::source_location::current()){
    if(!ok)throw std::runtime_error("Stage 84 check at line "+std::to_string(loc.line()));
}
template<class F> void reject(F f){
    try{f();}catch(const std::runtime_error&){return;}
    check(false);
}

void real64(Bytes& b,double v){
    auto n=std::bit_cast<std::uint64_t>(v);
    be(b,unsigned(n>>32));be(b,unsigned(n));
}
Bytes operation(unsigned id,const Bytes& body){
    Bytes ops;
    for(auto k:{1u,id,0x01030000u,0u,unsigned(body.size())})be(ops,k);
    add(ops,body);return ops;
}
Bytes bayer(unsigned tag,const Bytes& ops,bool baked=false){
    constexpr unsigned w=48,h=32,fields=13,offset=14+fields*12;
    Bytes b;
    auto field=[&](unsigned id,unsigned v,unsigned type=4,unsigned n=1){
        word(b,id,2);word(b,type,2);word(b,n);word(b,v);
    };
    word(b,0x2a4949);word(b,8);word(b,fields,2);
    field(256,w);field(257,h);field(258,16,3);field(259,1,3);field(262,32803,3);
    field(273,offset+unsigned(ops.size()));field(277,1,3);field(278,h);field(279,w*h*2);
    field(33421,0x20002,3,2);field(33422,0x02010100,1,4);field(50706,0x401,1,4);
    field(tag,ops.empty()?0u:offset,7,ops.empty()?4u:unsigned(ops.size()));word(b,0);
    check(b.size()==offset);add(b,ops);
    for(unsigned y=0;y<h;++y)for(unsigned x=0;x<w;++x){
        const bool selected=x>=3&&x<41&&y>=4&&y<28&&x%2==1&&y%3==1;
        word(b,selected?(baked?32768:2):1000+37*x+167*y,2);
    }
    return b;
}
}
