#pragma once
#include "benchmark.hpp"
#include "benchmark_scene.hpp"
#include <bit>
#include <stdexcept>
#include <utility>

// CPV-2 fixed profiles. No sample bytes or encoder dependencies.
namespace cpv::bench::encode {
inline void poll(std::stop_token stop){if(stop.stop_requested())throw Cancelled{};}
inline void le(Bytes& b,unsigned value,unsigned n=4){
    for(unsigned i=0;i<n;++i)b.push_back(std::uint8_t(value>>(8*i)));
}
inline void be(Bytes& b,unsigned value,unsigned n=4){
    while(n)b.push_back(std::uint8_t(value>>(8*--n)));
}
inline void append(Bytes& b,View data){b.insert(b.end(),data.begin(),data.end());}
inline void tag(Bytes& b,const char* s){b.insert(b.end(),s,s+4);}
struct Bits {
    Bytes b;
    unsigned used=0;
    void put(unsigned v,unsigned n=1){ // least-significant bit first
        while(n){
            if(!used)b.push_back(0);
            unsigned k=std::min(n,8-used);
            b.back()|=std::uint8_t((v&((1u<<k)-1))<<used);
            v>>=k;used=(used+k)&7;n-=k;
        }
    }
    void msb(unsigned v,unsigned n=1){
        while(n){
            if(!used)b.push_back(0);
            unsigned k=std::min(n,8-used);
            n-=k;
            b.back()|=std::uint8_t(((v>>n)&((1u<<k)-1))<<(8-used-k));
            used=(used+k)&7;
        }
    }
    void align(){used=0;}
    void trail(){msb(1);align();}
    void ue(unsigned v){
        auto n=std::bit_width(v+1u);
        msb(0,n-1);msb(v+1,n);
    }
};
// Binary arithmetic stream. A carry across a byte boundary changes only the
// trailing run of one bits, so renormalization is amortized constant time.
struct Interval {
    Bits bits;
    unsigned low=0,width,precision;
    explicit Interval(unsigned p,unsigned initial):width(initial),precision(p){}
    void offset(unsigned x){
        low+=x;
        if(low<(1u<<precision))return;
        low-=1u<<precision;
        for(auto i=bits.b.size();i>0;--i){
            auto& v=bits.b[i-1];
            v+=std::uint8_t(i==bits.b.size()&&bits.used?256>>bits.used:1);
            if(v)return;
        }
        throw std::logic_error("Arithmetic carry outside interval");
    }
    void shift(){
        bits.msb(low>>(precision-1));
        low=(low<<1)&((1u<<precision)-1);
        width*=2;
    }
    void select(unsigned base,unsigned size){
        offset(base);width=size;
        while(width<(1u<<(precision-1)))shift();
    }
    Bytes finish(){
        offset(width/2);bits.msb(low,precision);bits.align();
        return std::move(bits.b);
    }
};
struct Source {
    int w,h;
    Scene scene;
    std::stop_token stop;
    Rgba pixel(int x,int y,int frame=0)const{return sample(scene,x,y,w,h,frame);}
    // Limited-range BT.601 YCbCr for the fixed intra profiles.
    std::array<int,3> yuv(int x,int y)const{
        auto c=pixel(x,y);
        return {16+((66*c.r+129*c.g+25*c.b+128)>>8),
            128+((-38*c.r-74*c.g+112*c.b+128)>>8),
            128+((112*c.r-94*c.g-18*c.b+128)>>8)};
    }
};
Bytes jpeg(const Source&,bool progressive);
Bytes webp(const Source&,bool lossy,unsigned frames);
Bytes heif(const Source&,bool av1,bool ten);
Bytes jxl(const Source&,bool modular);
Bytes make(unsigned index,std::stop_token stop={});
}
