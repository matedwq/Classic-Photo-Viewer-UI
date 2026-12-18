#pragma once
#include "camera_raw.hpp"
#include <algorithm>
#include <bit>
#include <cstring>
#include <stdexcept>

namespace cpv::raw::camera {
using Bytes=std::span<const std::uint8_t>;
inline void require(bool ok){if(!ok)throw std::runtime_error("Invalid camera RAW data");}
[[noreturn]] inline void unsupported(){throw std::runtime_error("Unsupported camera RAW layout");}
inline Bytes part(Bytes data,std::size_t pos,std::size_t n){
    require(pos<=data.size()&&n<=data.size()-pos);
    return data.subspan(pos,n);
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
void sony(Sensor&,const Payload&);
void nikon(Sensor&,const Payload&);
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
