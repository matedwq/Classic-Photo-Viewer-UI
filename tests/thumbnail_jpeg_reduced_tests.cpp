#include "jpeg.hpp"
#include "decode_policy.hpp"
#include "jpeg_idct.hpp"
#include "thumbnail_jpeg_fixtures.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <numbers>
#include <random>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace {
unsigned checks=0;
void check(bool condition,const char* message){++checks;if(!condition)throw std::runtime_error(message);}
using Bytes=std::vector<std::uint8_t>;
Bytes decode64(std::string_view s){
    constexpr std::string_view alphabet="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    Bytes result;unsigned value=0,bits=0;
    for(char c:s){
        if(c=='=')break;
        const auto index=alphabet.find(c);if(index==alphabet.npos)throw std::runtime_error("fixture encoding");
        value=(value<<6)|static_cast<unsigned>(index);bits+=6;
        if(bits>=8){bits-=8;result.push_back(static_cast<std::uint8_t>(value>>bits));}
    }
    return result;
}
template<class F> void reject(F action){
    try{action();}catch(const std::exception&){++checks;return;}
    throw std::runtime_error("invalid reduced JPEG accepted");
}
// Independent direct 2-D, long-double reference: reconstruct every continuous
// full-size sample, then average the selected rectangular cells and round once.
// It deliberately does not use the production basis or separable IDCT.
long double continuous(const cpv::jpeg_idct::Block& block,unsigned x,unsigned y){
    long double value=128;
    for(unsigned v=0;v<8;++v)for(unsigned u=0;u<8;++u){
        const long double cu=u?1:std::sqrt(0.5L),cv=v?1:std::sqrt(0.5L);
        value+=0.25L*cu*cv*block[v*8+u]*
            std::cos((2*x+1)*u*std::numbers::pi_v<long double>/16)*
            std::cos((2*y+1)*v*std::numbers::pi_v<long double>/16);
    }
    return value;
}
void reference_block(const cpv::jpeg_idct::Block& block,unsigned reduction){
    const auto actual=cpv::jpeg_idct::reduced(block,reduction);
    const unsigned side=8/reduction;
    for(unsigned y=0;y<side;++y)for(unsigned x=0;x<side;++x){
        long double value=0;
        for(unsigned dy=0;dy<reduction;++dy)for(unsigned dx=0;dx<reduction;++dx)
            value+=continuous(block,x*reduction+dx,y*reduction+dy);
        value/=reduction*reduction;
        // Near-exact half-integer references are inherently sensitive to the
        // transcendental library. Those are separately covered with exact DC
        // and cancellation fixtures; random comparisons require a clear side.
        const auto clipped=std::clamp(value,0.0L,255.0L);
        if(std::abs(clipped-std::floor(clipped)-0.5L)<1e-9L)continue;
        check(actual[y*side+x]==std::lround(clipped),"reduced IDCT vs direct 2-D reference");
    }
}
}
int main(){try{
    for(unsigned denominator:{0u,3u,5u,16u,~0u}){
        reject([&]{(void)cpv::jpeg_idct::reduced({},denominator);});
        reject([&]{(void)cpv::decode_jpeg_reduced({},denominator);});
    }
    for(int dc:{-32768,-1028,-4,0,4,1020,32767})for(unsigned reduction:{2u,4u,8u}){
        cpv::jpeg_idct::Block block{};block[0]=dc;
        const auto values=cpv::jpeg_idct::reduced(block,reduction);
        const auto expected=std::lround(std::clamp(128.0+dc/8.0,0.0,255.0));
        for(unsigned k=0;k<(8/reduction)*(8/reduction);++k)check(values[k]==expected,"exact reduced DC rounding");
    }
    for(unsigned reduction:{2u,4u,8u})for(unsigned frequency=1;frequency<64;++frequency){
        cpv::jpeg_idct::Block block{};block[frequency]=247;
        reference_block(block,reduction);
    }
    std::mt19937 random(0x6d513ab7u);
    for(unsigned sample=0;sample<64;++sample){
        cpv::jpeg_idct::Block block{};
        for(auto& value:block)value=static_cast<int>(random()%513)-256;
        for(unsigned reduction:{2u,4u,8u})reference_block(block,reduction);
        check(cpv::jpeg_idct::reduced(block,1)==cpv::jpeg_idct::transform(block),"scale 1 exact IDCT dispatch");
    }
    // Single 8x8 grayscale block. A category-10 DC value followed by
    // immediate EOB puts every output sample on a rounding boundary.
    Bytes flat{255,216,255,219,0,67,0};
    flat.insert(flat.end(),64,1);
    flat.insert(flat.end(),{255,192,0,11,8,0,8,0,8,1,1,17,0,255,196,0,38});
    for(unsigned table:{0u,16u}){
        flat.push_back(static_cast<std::uint8_t>(table));
        flat.push_back(1);
        flat.insert(flat.end(),15,0);
        flat.push_back(table?0:10);
    }
    flat.insert(flat.end(),{255,218,0,8,1,1,0,0,63,0});
    for(unsigned dc=3;dc<512;dc+=8){
        auto bytes=flat;
        const unsigned bits=(dc<<5)|15;
        bytes.insert(bytes.end(),{static_cast<std::uint8_t>(bits>>8),
                                   static_cast<std::uint8_t>(bits),255,217});
        for(unsigned reduction:{1u,2u,4u,8u}){
            auto fast=cpv::decode_jpeg_reduced(bytes,reduction);
            cpv::ScopedDecodePolicy scalar({true,true});
            check(fast.pixels==cpv::decode_jpeg_reduced(bytes,reduction).pixels,
                  "DC-only scan must match scalar rounding at every scale");
        }
    }
    for(const auto& pair:thumbnail_jpeg_fixture::pairs){
        const auto baseline=decode64(pair.baseline),progressive=decode64(pair.progressive);
        for(unsigned reduction:{1u,2u,4u,8u}){
            const auto a=cpv::decode_jpeg_reduced(baseline,reduction);
            const auto b=cpv::decode_jpeg_reduced(progressive,reduction);
            check(a.width==(pair.w+reduction-1)/reduction&&a.height==(pair.h+reduction-1)/reduction,
                "odd reduced JPEG geometry");
            check(a.width==b.width&&a.height==b.height&&a.pixels==b.pixels,
                "baseline/progressive reduced coefficient parity");
            if(reduction==1)check(a.pixels==cpv::decode_jpeg(baseline).pixels,"scale 1 unchanged JPEG result");
            for(std::size_t n=0;n<progressive.size();++n)
                reject([&]{(void)cpv::decode_jpeg_reduced(std::span(progressive).first(n),reduction);});
        }
    }
    std::cout<<"Thumbnail reduced JPEG: "<<checks<<" checks PASS\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
