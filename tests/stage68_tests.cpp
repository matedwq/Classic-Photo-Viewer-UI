#include "artwork_test_zip.hpp"
#include "benchmark_encode.hpp"
#include "decode_policy.hpp"
#include "jpeg.hpp"
#include "camera_codec.hpp"
#include "camera_raw.hpp"
#include "dng.hpp"
#include "jpeg_idct.hpp"
#include "tiff.hpp"
#include <algorithm>
#include <iostream>
#include <source_location>
#include <stdexcept>

namespace {
using namespace cpv;
void check(bool ok,std::source_location loc=std::source_location::current()){
    if(!ok)throw std::runtime_error("Stage 68 check at line "+std::to_string(loc.line()));
}
template<class F> void reject(F f){
    try{f();}catch(const std::runtime_error&){return;}
    check(false);
}
struct Tiff {
    Bytes b{'I','I',42,0,8,0,0,0};
    void tag(unsigned key,unsigned value,unsigned type=4,unsigned n=1){
        word(b,key,2);word(b,type,2);word(b,n);word(b,value);
    }
};
void linear(){
    // Six strips, stored in reverse order. The last strip of every
    // component is short. Check every word before any display conversion.
    for(unsigned depth:{8,12,16})for(unsigned compression:{1,8}){
        Tiff t;
        auto& b=t.b;
        word(b,12,2);
        t.tag(256,24);t.tag(257,17);t.tag(258,192,3,3);
        t.tag(259,compression,3);t.tag(262,34892,3);t.tag(273,200,4,6);
        t.tag(277,3,3);t.tag(278,10);t.tag(279,224,4,6);
        t.tag(284,2,3);t.tag(317,1,3);t.tag(50706,0x401,1,4);
        word(b,0);b.resize(256);
        for(unsigned k=0;k<3;++k)le(b,192+2*k,depth,2);
        auto value=[&](unsigned c,unsigned y,unsigned x){
            return (c*269+y*29+x*127+1)&((1u<<depth)-1);
        };
        for(int i=5;i>=0;--i){
            Bytes payload;
            unsigned first=i%2*10;
            for(unsigned y=first;y<std::min(first+10,17u);++y){
                for(unsigned x=0;x<24;x+=2){
                    auto a=value(i/2,y,x),z=value(i/2,y,x+1);
                    if(depth==12){
                        payload.push_back(std::uint8_t(a>>4));
                        payload.push_back(std::uint8_t((a<<4)|(z>>8)));
                        payload.push_back(std::uint8_t(z));
                    }else{word(payload,a,depth/8);word(payload,z,depth/8);}
                }
            }
            if(compression==8)payload=deflate::encode_zlib(payload);
            le(b,200+4*i,unsigned(b.size()));
            le(b,224+4*i,unsigned(payload.size()));
            add(b,payload);
        }
        auto s=raw::unpack_dng(b);
        check(s.width==24&&s.height==17&&s.samples.size()==24*17*3);
        for(unsigned j=0;j<s.samples.size();++j)
            check(s.samples[j]==value(j%3,j/72,(j/3)%24));
        check(decode_dng(b).width==24&&reduced_dng(b,8).width==8);
        auto broken=b;
        std::copy_n(b.data()+200,4,broken.data()+208);
        reject([&]{raw::unpack_dng(broken);});
        b.pop_back();
        reject([&]{raw::unpack_dng(b);});
    }
}
void sony(std::string_view model,unsigned width,unsigned height,unsigned activeWidth,unsigned activeHeight){
    constexpr unsigned plane=512u<<10;
    const unsigned size=width*height*8;
    Tiff t;
    auto& b=t.b;
    word(b,6,2);
    t.tag(254,1);t.tag(271,512,2,5);t.tag(272,520,2,10);t.tag(330,128);
    t.tag(513,65536);t.tag(514,8000);word(b,0);
    b.resize(128);word(b,15,2);
    t.tag(256,width);t.tag(257,height);t.tag(258,544,3,4);t.tag(259,1);
    t.tag(262,32892);t.tag(273,560,4,2);t.tag(277,4);
    t.tag(278,height/2);t.tag(279,568,4,2);t.tag(284,1);
    t.tag(0x7310,576,3,4);t.tag(0x7313,584,8,4);
    t.tag(50717,16383);t.tag(50719,592,4,2);t.tag(50720,600,4,2);word(b,0);
    b.resize(256u<<10);
    std::memcpy(b.data()+512,"SONY",5);
    std::memcpy(b.data()+520,model.data(),model.size());
    for(unsigned k=0;k<4;++k){
        le(b,544+2*k,14,2);le(b,576+2*k,512,2);le(b,584+2*k,1024,2);
    }
    le(b,560,plane+size/2);le(b,564,plane);
    le(b,568,size/2);le(b,572,size/2);
    le(b,600,activeWidth);le(b,604,activeHeight);
    auto inspect=[&]{return camera_preview_range(b,plane+size,256);};
    check(camera_signature(b)=="ARQ"&&inspect().offset==65536&&inspect().size==8000);
    le(b,578,506,2);le(b,580,511,2);check(inspect().size==8000);
    if(model=="ILCE-1"){
        // Generate a complete four-channel source on demand. The second
        // physical strip contains the first rows of the logical image.
        TiffInput source(plane+size,&b,[](void* ctx,std::uint64_t at,std::span<std::uint8_t> dst){
            if(!at){
                const auto& prefix=*static_cast<const Bytes*>(ctx);
                check(dst.size()==prefix.size());
                std::copy(prefix.begin(),prefix.end(),dst.begin());
                return;
            }
            check(at>=plane&&dst.size()%8==0);
            std::uint8_t r=at>=plane+8672u*5784u*4?10:20;
            const std::array<std::uint8_t,8> sample{r,4,0,5,1,6,1,7};
            for(std::size_t i=0;i<dst.size();i+=8)std::memcpy(dst.data()+i,sample.data(),8);
        });
        auto sensor=unpack_sony_arq(source);
        check(sensor.black==std::vector<double>({512,1017,512}));
        check(sensor.samples.size()==3ull*width*height);
        check(sensor.samples[0]==1034&&sensor.samples[1]==2817&&sensor.samples[2]==1793);
        check(sensor.samples[3ull*width*(height/2)]==1044);
    }
    le(b,578,16383,2);reject(inspect);le(b,578,512,2);
    reject([&]{camera_preview_range(b,plane+size-1,256);});
    le(b,560,plane+size/2-8);reject(inspect);
    le(b,560,plane+size/2);le(b,550,12,2);reject(inspect);
    le(b,550,14,2);b[528]='9';reject([&]{unpack_sony_arq(TiffInput(b));});
}
void nikon(){
    auto make=[](unsigned span){
        Bytes b(149);
        auto set=[&](std::size_t offset,unsigned n,unsigned width=4){
            for(unsigned i=width;i;--i){b[offset+i-1]=std::uint8_t(n);n>>=8;}
        };
        set(0,0xff10ff50);set(4,34,2);set(38,0xff120027);set(50,128,2);set(52,20,2);
        set(54,span);set(58,0x04040812);set(62,0x44105114);set(69,1008,2);
        set(73,65536,3);set(76,32768,2);set(79,0xff13000e);
        for(unsigned k=0;k<4;++k)set(83+3*k,k==2?0xe1100u:0xe1151u,3);
        set(95,0xff140034);
        add(b,{255,21,0,6,0,0,0x11,0x22});
        for(unsigned i=0;i<5;++i){
            if(i%span==0)add(b,{255,32,0,4,0,std::uint8_t(i/span)});
            auto off=b.size();b.resize(off+12);set(off,8*16,3);
            for(unsigned packet=0;packet<8;++packet){
                const auto p=b.size();
                b.resize(p+16);b[p]=128;set(p+3,9<<7,3);
            }
        }
        add(b,{255,17});set(42,unsigned(b.size()));
        b.resize(b.size()+7);return b;
    };
    auto read=[](const Bytes& b){
        raw::Sensor s;s.width=128;s.height=20;s.depth=14;s.samples.resize(128*20);
        raw::camera::nikon_he(s,b);
        return s.samples;
    };
    for(auto span:{1u,2u,16u}){
        auto bytes=make(span);
        check(std::ranges::all_of(read(bytes),[](auto v){return v==1008;}));
        bytes.back()=1;reject([&]{read(bytes);});
        bytes.back()=0;bytes[152]=0;reject([&]{read(bytes);});
        bytes[152]=6;bytes[57]=0;reject([&]{read(bytes);});
    }
}
void previews(){
    Bytes jpeg{255,216,255,224,0,3,0,255,192,0,11,8,0,96,1,0,1,1,17,0};
    check(raw::camera::preview_dimensions(jpeg)==std::pair{256u,96u});
    jpeg[10]=12;
    check(!raw::camera::preview_dimensions(jpeg).first);
    jpeg[10]=11;jpeg[3]=218;
    check(!raw::camera::preview_dimensions(jpeg).first);
}
void sequential(){
    // Uneven bottom edge, short final batch, two lane counts. Exercise
    // early EOB and compare every sample against serial decoding.
    for(auto w:{560,2144,2608}){
        const int h=w==560?507:w==2144?1031:2449;
        auto data=bench::encode::jpeg({w,h,bench::Scene::landscape,{}},false);
        auto native=decode_jpeg(data);
        ScopedDecodePolicy serial({true,true});
        check(native.pixels==decode_jpeg(data).pixels);
    }
}
void gradients(){
    // Both sparse axes, extreme amplitudes and one off-axis coefficient.
    for(unsigned step:{1,8})for(int j=-500;j<=500;++j){
        jpeg_idct::Block b{};
        for(int i=0;i<8;++i)b[step*i]=(i*j*127)%1031-515;
        check(jpeg_idct::transform(b)==jpeg_idct::scalar(b));
        b[9]=1;
        check(jpeg_idct::transform(b)==jpeg_idct::scalar(b));
    }
}
}
int main()try{
    linear();
    sony("ILCE-7RM5",9600,6376,9504,6336);
    sony("ILCE-1",8672,5784,8640,5760);
    sony("ILCE-1M2",8672,5784,8640,5760);
    nikon();gradients();previews();sequential();
    std::cout<<"Linear RGB planes, Pixel Shift, Nikon HE slices and JPEG axes passed\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
