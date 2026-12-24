#include "camera_codec.hpp"
#include "thumbnail_rows.hpp"
#include <iostream>
#include <stdexcept>

using namespace cpv;
namespace {
void check(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
template<class F> void rejects(F fn){
    try{fn();}catch(const std::runtime_error&){return;}
    throw std::runtime_error("Unexpected acceptance");
}
template<unsigned step,bool alpha>
void rows_test(unsigned w,unsigned h,unsigned edge,unsigned batch,bool flip){
    const auto pitch=std::size_t(w)*step+3;
    std::vector<std::uint8_t> bytes(h*pitch-3);
    unsigned state=45503;
    for(auto& x:bytes){
        state=state*1664525u+1013904223u;
        x=std::uint8_t(state>>24);
    }
    ThumbnailRows serial(w,h,edge,{}, {},flip),parallel(w,h,edge,{}, {},flip);
    {
        ScopedDecodePolicy scope({true,true,true});
        for(unsigned y=0;y<h;++y)serial.append<step,alpha>(std::span(bytes).subspan(y*pitch,w*step));
    }
    for(unsigned y=0;y<h;y+=batch)
        parallel.batch<step,alpha>(std::span(bytes).subspan(y*pitch),pitch,std::min(batch,h-y));
    auto a=serial.finish(),b=parallel.finish();
    check(a.width==b.width&&a.height==b.height&&a.has_alpha==b.has_alpha&&
          a.pixels==b.pixels,"Band split changed premultiplied pixels");
}
void wavelet(){
    // A single 32 x 32 mosaic. Zero detail, zero LL differences.
    // Exercise both partial chunks and the full middle chunk.
    std::vector<std::uint8_t> bytes(32+128+13*80);
    bytes[0]=1;bytes[8]=32;bytes[24]=32;bytes[28]=32;
    auto tile=bytes.data()+32;
    tile[9]=32;tile[11]=16;tile[12]=0x3d;tile[14]=0x6e;
    auto part=tile+128;
    for(unsigned j=0;j<5;++j){
        unsigned n=j==4?1:3;
        tile[18+3*j]=std::uint8_t(5*n);
        tile[48+16*j]=std::uint8_t(n);
        for(unsigned c=0;c<n;++c,part+=80){
            tile[51+16*j+3*c]=5;
            part[1]=1;part[4]=3;part[5]=64;
            part[6]=j==0||j==4?64:192;part[8]=3;
            auto bits=[&](unsigned start){
                part[16+start/8]|=std::uint8_t(128u>>(start%8));
            };
            for(unsigned m=0;m<3;++m)bits(11+(part[6]==64?20:28)*m);
        }
    }
    raw::Sensor s;
    s.width=s.height=32;s.samples.resize(1024);
    auto decode=[&]{raw::camera::sony_wavelet(s,bytes);};
    decode();
    check(std::all_of(s.samples.begin(),s.samples.end(),[](auto x){return x==1234;}),"Sony response");
    bytes[16]=2;rejects(decode);bytes[16]=0;
    tile[51]=0;rejects(decode);tile[51]=5;
    tile[128+16]=255;rejects(decode);tile[128+16]=0;
    bytes.pop_back();rejects(decode);
}
void calibration(){
    raw::Sensor s;
    s.width=s.height=s.right=s.bottom=s.w=s.h=1024;
    s.pattern={0,1,1,2};s.bayer=true;s.channels=1;s.depth=16;
    s.black={20,50,80,110};s.black_w=s.black_h=2;s.white.fill(63000);
    s.samples.resize(1024*1024);
    for(unsigned i=0;i<s.samples.size();++i)s.samples[i]=std::uint16_t(i*23u);
    auto a=raw::render(s);
    // A zero-valued delta disables the optimized phase tables.
    s.delta_v.assign(1024,0);
    check(raw::render(s).pixels==a.pixels,"CFA black levels");
    s.delta_v.clear();
    s.rgb_gain.width=s.rgb_gain.height=1;s.rgb_gain.gains={1.f,.75f,.5f};
    s.orientation=6;
    auto gain=raw::render(s);
    s.warp=true;s.warp_x=s.warp_y=.5;
    for(auto& coeff:s.distortion)coeff[0]=1;
    check(gain.pixels==raw::render(s).pixels,"Linear gain versus identity warp");
}
}
int main()try{
    rows_test<3,false>(4000,3000,256,173,true);
    rows_test<4,false>(2017,1103,257,299,false);
    rows_test<4,true>(1920,1080,256,1080,false);
    rows_test<4,true>(3011,997,63,207,true);
    rows_test<3,false>(1280,960,4,250,false);
    wavelet();calibration();
    std::cout<<"Stage 20 sensor and thumbnail checks passed\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
