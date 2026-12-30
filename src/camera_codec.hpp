#pragma once
#include "camera_raw.hpp"
#include <algorithm>
#include <bit>
#include <cstring>
#include <stdexcept>
#include <utility>

namespace cpv::raw::camera {
using Bytes=std::span<const std::uint8_t>;
inline void require(bool ok){if(!ok)throw std::runtime_error("Invalid camera RAW data");}
[[noreturn]] inline void unsupported(){throw std::runtime_error("Unsupported camera RAW layout");}
inline Bytes part(Bytes data,std::size_t pos,std::size_t n){
    require(pos<=data.size()&&n<=data.size()-pos);
    return data.subspan(pos,n);
}
// Camera profiles specify sensor units. A maker note may instead use
// the ADC scale of the ordinary exposure, even on a high-resolution shot.
inline void capture_levels(Sensor& s,std::string_view format,std::string_view model,
                           unsigned profile_black,unsigned profile_white){
    if(s.black.empty())s.black={double(profile_black)};
    else if(format=="ORF"&&(model=="OM-3"||model=="OM-1MarkII")&&
            s.depth==16&&profile_white==16383&&profile_black>=1000&&
            std::all_of(s.black.begin(),s.black.end(),[](double v){return v>0&&v<512;})){
        for(auto& v:s.black)v*=4;
    }
    // Alternate 12- and 14-bit NEFs can have identical geometry.
    const bool variable=format=="NEF"&&(model=="NIKON D800"||model=="NIKON D300"||
        model=="NIKON D3"||model=="NIKON D700"||model=="NIKON D850"||model=="NIKON Z 7"||
        model=="NIKON D5300"||model=="NIKON D810"||model=="NIKON D500"||
        model=="NIKON D6"||model=="NIKON Z 6"||model=="NIKON Z 6_2"||model=="NIKON Z fc");
    if(variable&&s.depth==12&&profile_white==16383)s.black[0]*=.25;
    if(variable&&s.depth==14&&profile_white==4095)s.black[0]*=4;
    s.white.fill(variable?(1u<<s.depth)-1:profile_white);
}
struct Data{
    Bytes b;
    bool le=false;
    unsigned get(std::size_t pos,unsigned n=4)const{
        auto s=part(b,pos,n);
        unsigned v=0;
        for(unsigned i=0;i<n;++i)v=(v<<8)|s[le?n-1-i:i];
        return v;
    }
    unsigned word(std::size_t pos)const{return get(pos,2);}
};
// Inspect only the header. The JPEG reader still validates the entire
// selected image before it is used for a thumbnail or colour reference.
inline std::pair<unsigned,unsigned> preview_dimensions(Bytes b){
    if(b.size()<4||b.size()>64*1024*1024||b[0]!=255||b[1]!=216)return {};
    Data data{b};
    for(std::size_t k=2;k+9<=b.size()&&k<1024*1024;){
        if(b[k]!=255)return {};
        const auto code=b[k+1];
        if(code==218||code==217)return {};
        const auto n=data.word(k+2);
        if(n<2||n>b.size()-k-2)return {};
        if(code>=192&&code<=194&&n>=8)return {data.word(k+7),data.word(k+5)};
        k+=2+n;
    }
    return {};
}
// MSB-first codes. Prefix lookup may look across the final byte but
// consumption always validates the number of physically present bits.
class Bits{
    Bytes data;
    unsigned cache=0,left=0;
public:
    explicit Bits(Bytes input):data(input){}
    std::size_t remaining_whole_bytes()const{return data.size()+left/8;}
    unsigned peek(unsigned n){
        require(n<=24);
        while(left<n){
            if(data.empty())return (cache<<(n-left))&((1u<<n)-1);
            cache=(cache<<8)|data[0];data=data.subspan(1);left+=8;
        }
        return (cache>>(left-n))&((1u<<n)-1);
    }
    void skip(unsigned n){require(left>=n);left-=n;}
    unsigned read(unsigned n){auto x=peek(n);skip(n);return x;}
    unsigned zeros(unsigned limit){
        unsigned n=std::min<unsigned>(std::countl_zero(peek(limit))-(32-limit),limit);
        skip(n+(n<limit));return n;
    }
};
struct Payload{
    Bytes stream;
    Data meta;
    std::array<Data,9> stripes{};
    std::array<unsigned,4> curve{};
    unsigned packing{},version{},tile_width{},header{};
    bool le{};
};
CameraInfo foveon(Bytes bytes,Sensor* sensor);
void calibrate_quattro(Sensor&);
void sony(Sensor&,const Payload&);
void nikon(Sensor&,const Payload&);
void sony_wavelet(Sensor&,Bytes);
void nikon_he(Sensor&,Bytes);
void compressed_raf(Sensor&,Bytes);
void pentax(Sensor&,const Payload&);
void olympus(Sensor&,const Payload&);
void canon_crw(Sensor&,const Payload&);
void hasselblad(Sensor&,const Payload&);
void panasonic(Sensor&,const Payload&);
void samsung(Sensor&,const Payload&);
void crx(Sensor&,const Payload&,bool half=false);
}
