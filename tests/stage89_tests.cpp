#include "decode_policy.hpp"
#include "dng.hpp"
#include "hevc_color.hpp"
#include "image_decode.hpp"
#include "raw.hpp"
#include "raw_jpeg.hpp"
#include "thumbnail_decode.hpp"
#include "vvc.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <iostream>
#include <source_location>
#include <stdexcept>
#include <string>
#include <string_view>

namespace {
using namespace cpv;
using B=std::vector<std::uint8_t>;
void check(bool ok,std::source_location at=std::source_location::current()){
    if(!ok)throw std::runtime_error("Image mismatch at line "+std::to_string(at.line()));
}
template<class F> void reject(F f){
    try{f();}catch(const std::runtime_error&){return;}
    check(false);
}
void pictures(){
    struct Reference {
        std::string_view name;
        unsigned side,transfer;
        std::uint64_t sums[3];
        std::string_view bytes;
    };
    static constexpr Reference images[]{
#include "stage89_vvc.inc"
    };
    auto nib=[](char v){return v>='a'?v-'a'+10:v-'0';};
    for(auto& ref:images){
        B input;
        for(std::size_t i=0;i<ref.bytes.size();i+=2)
            input.push_back(std::uint8_t(nib(ref.bytes[i])*16+nib(ref.bytes[i+1])));
        auto decoded=decode_vvc_intra(input,16384);
        for(unsigned k=0;k<3;++k){
            std::uint64_t hash=0;
            for(auto word:decoded.planes[k].samples)hash=hash*131+word;
            check(hash==ref.sums[k]);
        }
        if(ref.transfer){
            check(decoded.vui&&decoded.vui->transfer==ref.transfer&&decoded.vui->full_range);
            check(decoded.vui->primaries==9&&decoded.vui->matrix==9&&decoded.vui->chroma_top==1);
        }
        bool preview=true;
        auto im=decode_for_viewer(input,preview);
        check(!preview&&im.width==ref.side&&im.height==ref.side);
        if(ref.transfer){
            auto color=hevc_vui_color(decoded.vui);color.display=true;
            check(im.pixels==hevc_to_bgra(decoded,color).pixels);
        }
        auto thumb=decode_thumbnail(input,16);
        check(thumb.info.path=="vvic-primary"&&thumb.bitmap.width==16&&thumb.bitmap.height==16);
        reject([&]{decode_vvc_intra(input,ref.side*ref.side-1);});
        input.pop_back();
        reject([&]{decode_vvc_intra(input,16384);});
    }
}

// Linear RGB, tiled gain field, a neutral ramp and half-pixel sample positions.
B linearDng(unsigned type,bool invalid=false){
    const unsigned w=48,h=32,num=12,bits=14+num*12,offset=bits+6;
    B data(offset);
    auto le=[&](unsigned at,unsigned n,unsigned bytes=4){
        while(bytes--){data[at++]=std::uint8_t(n);n>>=8;}
    };
    auto be=[&](std::uint64_t value,unsigned size=4){
        while(size--)data.push_back(std::uint8_t(value>>(8*size)));
    };
    auto real=[&](float value){be(std::bit_cast<std::uint32_t>(value));};
    for(unsigned v:{2u,2u})be(v);
    for(auto v:{1.,1.,0.,0.})be(std::bit_cast<std::uint64_t>(v),8);
    be(invalid?0xffffffffu:2);
    for(float f:{.25f,.5f,.25f,0.f,0.f})real(f);
    if(type!=4){be(type);real(1);real(1);real(2);}
    for(int y=0;y<2;++y)for(int x=0;x<2;++x)for(int z=0;z<2;++z){
        int high=(x+y+z)&1;
        if(type==0)be(high?255:0,1);
        else if(type==1)be(high?65535:0,2);
        else if(type==2)be(high?0x4000:0x3c00,2);
        else real(high?2.f:1.f);
    }
    unsigned pixels=unsigned(data.size());
    for(unsigned i=0;i<w*h*3;++i)data.push_back(std::uint8_t(2*((i/3)%w)));
    le(0,0x002a4949);le(4,8);le(8,num,2);
    unsigned p=10;
    auto field=[&](unsigned tag,unsigned value,unsigned kind=4,unsigned count=1){
        le(p,tag,2);le(p+2,kind,2);le(p+4,count);le(p+8,value);p+=12;
    };
    field(256,w);field(257,h);field(258,bits,3,3);field(259,1,3);
    field(262,34892,3);field(273,pixels);field(277,3,3);field(278,h);field(279,w*h*3);
    field(284,1,3);field(50706,0x701,1,4);field(type==4?52525:52544,offset,7,pixels-offset);
    for(unsigned k=0;k<3;++k)le(bits+2*k,8,2);
    return data;
}
void mobile(){
    for(unsigned type=0;type<=4;++type){
        auto s=raw::unpack_dng(linearDng(type));
        check(s.profile.gains.size()==8);
        auto im=raw::render(s);
        check(raw::render_dng_thumbnail(s,48,32).pixels==im.pixels);
        for(unsigned y=0;y<32;++y)for(unsigned x=0;x<48;++x){
            // Explicit weighted sum over all eight corners, in double precision.
            double in=x*2/255.,gain=0;
            for(unsigned k=0;k<8;++k){
                auto weight=[](unsigned high,double t){return high?t:1-t;};
                gain+=(1+std::popcount(k)%2)*weight(k&4,(y+.5)/32)*
                      weight(k&2,(x+.5)/48)*weight(k&1,2*in);
            }
            double v=in*gain;
            int expected=int(std::lround(255*(v<=.0031308?12.92*v:1.055*std::pow(v,1/2.4)-.055)));
            for(unsigned c=0;c<3;++c)check(std::abs(im.pixels[4*(48*y+x)+c]-expected)<=1);
        }
        auto bad=raw::unpack_dng(linearDng(type,true));
        check(bad.profile.gains.empty()&&bad.samples==s.samples);
    }
}
void restart(){
    // A DC table with category zero, one code per component. Every
    // eight rows has a restart and the final interval is incomplete.
    const unsigned w=1024,h=1027;
    B bytes{255,216,255,196,0,20,0,1};
    bytes.insert(bytes.end(),16,0);
    bytes.insert(bytes.end(),{255,195,0,17,12,4,3,4,0,3,0,17,0,1,17,0,2,17,0,
        255,221,0,4,32,0,255,218,0,12,3,0,0,1,0,2,0,1,0,0});
    auto first=bytes.size()+3*w;
    for(unsigned j=0;j<h;j+=8){
        if(j)bytes.insert(bytes.end(),{255,std::uint8_t(208+((j/8-1)%8))});
        bytes.insert(bytes.end(),std::min(8u,h-j)*w*3/8,0);
    }
    bytes.insert(bytes.end(),{255,217});
    auto decode=[&]{return raw::lossless_jpeg(bytes,3*w,h,12,false,3);};
    auto samples=decode();
    check(std::ranges::all_of(samples,[](auto a){return a==2048;}));
    {ScopedDecodePolicy policy({true,true});check(samples==decode());}
    bytes[first+1]=211;reject(decode);
    bytes[first+1]=0;reject(decode);
}
}
int main()try{
    pictures();mobile();restart();
    std::cout<<"VVC, linear RGB colour and independent JPEG intervals passed\n";
}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
