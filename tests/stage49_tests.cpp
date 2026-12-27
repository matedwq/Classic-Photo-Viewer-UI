#include "artwork_test_zip.hpp"
#include "camera_package.hpp"
#include "camera_codec.hpp"
#include "dng.hpp"
#include "image_decode.hpp"
#include "thumbnail_decode.hpp"
#include <iostream>
#include <stdexcept>

namespace {
using namespace cpv;

void check(bool value){
    if(!value)throw std::runtime_error("sensor or camera package regression");
}
Bytes capture(bool floating=false){
    // Little-endian 8-bit RGGB sensor with a right-angle rotation.
    constexpr unsigned w=24,h=16;
    const unsigned fields=floating?16:15;
    Bytes b{'I','I',42,0,8,0,0,0};
    word(b,fields,2);
    auto tag=[&](unsigned id,unsigned value,unsigned type=4,unsigned count=1){
        word(b,id,2);word(b,type,2);word(b,count);word(b,value);
    };
    tag(256,w);tag(257,h);tag(258,floating?24:8,3);tag(259,1,3);tag(262,32803,3);
    tag(273,14+12*fields);tag(274,6,3);tag(277,1,3);tag(278,h);tag(279,w*h*(floating?3:1));
    if(floating)tag(339,3,3);
    tag(33421,0x20002,3,2);tag(33422,0x02010100,1,4);tag(50706,0x401,1,4);
    tag(50714,1);tag(50717,255);word(b,0);
    for(unsigned i=0;i<w*h;++i){
        if(floating){
            const unsigned codes[]={0x3f8000,0x400001,0x000001,0xc00000};
            word(b,codes[i%4],3);
        }else b.push_back(std::uint8_t(1+i%254));
    }
    return b;
}
Bytes manifest(std::string name){
    return bytes("<Manifest><File><RawPath>"+name+"</RawPath></File></Manifest>");
}
void reject(const Bytes& z){
    bool view=false,thumb=false;
    try{(void)decode_image(z);}catch(const std::runtime_error&){view=true;}
    try{(void)decode_thumbnail(z,96);}catch(const std::runtime_error&){thumb=true;}
    check(view&&thumb);
}
void packed_pages(){
    using namespace raw;
    for(unsigned depth:{12u,14u}){
        Sensor s;
        s.depth=depth;
        camera::capture_levels(s,"NEF","NIKON D6",252,4095);
        check(s.black[0]==(depth==14?1008:252)&&s.white[0]==(1u<<depth)-1);
        // Exercise both sides of the 8192-byte wrap and a partial last page.
        const unsigned sites=128/depth,mask=(1u<<depth)-1;
        s.width=sites*17;s.height=61;
        s.samples.resize(s.width*s.height);
        auto code=[&](unsigned i){return (i*73+1657)&mask;};
        Bytes input(2*16384);
        for(unsigned i=0;i<s.samples.size();++i){
            const unsigned block=i/sites;
            for(unsigned bit=0;bit<depth;++bit){
                const unsigned pos=128*(block%1024)+(i%sites)*depth+bit;
                const auto index=16384*(block/1024)+(pos/8+8184)%16384;
                input[index]|=std::uint8_t(((code(i)>>bit)&1)<<(pos%8));
            }
        }
        camera::Payload payload;
        payload.version=5;
        for(unsigned pad:{0u,4u}){
            if(depth==14&&pad)continue;
            input.resize((2+pad)*16384,0xff);
            payload.stream=input;
            camera::panasonic(s,payload);
            for(unsigned i=0;i<s.samples.size();++i)check(s.samples[i]==code(i));
        }
        input.resize(32769);
        for(unsigned length:{16384u,32767u,32769u}){
            payload.stream=std::span(input).first(length);
            bool rejected=false;
            try{camera::panasonic(s,payload);}catch(const std::runtime_error&){rejected=true;}
            check(rejected);
        }
    }
}
void preview_window(){
    // Start mid-stream and retain only a suffix with a complete history.
    Bytes input(43,19),expected;
    for(unsigned i=0;i<3;++i){
        input.push_back(i==2?1:0);
        word(input,16384,2);
        word(input,65535-16384,2);
        input.insert(input.end(),16384,std::uint8_t(37+i));
        expected.insert(expected.end(),16384,std::uint8_t(37+i));
    }
    auto decode=[&]{return layers::CameraPackage::preview_tail(input,65536);};
    check(decode()==expected);
    input[46]^=1;
    check(decode().empty());
    input[46]^=1;
    input.pop_back();
    bool rejected=false;
    try{(void)decode();}catch(const std::runtime_error&){rejected=true;}
    check(rejected);
}
void run(){
    preview_window();
    packed_pages();
    auto fp=capture(true);
    auto samples=raw::unpack_dng(fp);
    check(samples.samples.empty()&&samples.floating.size()==24*16);
    check(samples.floating[0]==1.5f&&samples.floating[1]==2.f+0x1p-15f&&
          samples.floating[2]==0x1p-78f&&samples.floating[3]==-2.f);
    check(decode_dng(fp).width==16&&decode_thumbnail(fp,8).bitmap.height==8);
    fp.back()=127;
    bool nonfinite=false;
    try{(void)raw::unpack_dng(fp);}catch(const std::runtime_error&){nonfinite=true;}
    check(nonfinite);
    const auto original=capture();
    const auto image=decode_dng(original);
    const auto sensor=raw::unpack_dng(original);
    const auto index=manifest("0.DNG");
    for(bool compress:{false,true}){
        auto z=zip({{"CaptureOne/Settings50/0.DNG.cos",bytes("settings")},
                    {"0.DNG",original},{"manifest.xml",index},{"manifest50.xml",index}},compress);
        layers::Archive archive{TiffInput(z)};
        layers::CameraPackage package(archive);
        check(raw::unpack_dng(package.original(archive)).samples==sensor.samples);
        auto scene=parse_scene(z);
        check(scene.info.format=="EIP"&&scene.info.width==image.width&&scene.info.height==image.height);
        check(scene.poster(0).pixels==image.pixels&&decode_image(z).pixels==image.pixels);
        bool preview=true;
        check(decode_for_viewer(z,preview).pixels==image.pixels&&!preview);
        for(auto edge:{11u,96u,128u,256u,512u,1024u}){
            auto a=decode_thumbnail(z,edge),b=decode_thumbnail(original,edge);
            check(a.info.format=="EIP"&&a.bitmap.pixels==b.bitmap.pixels&&
                  a.bitmap.width==b.bitmap.width&&a.bitmap.height==b.bitmap.height);
        }
        z[package.offset+package.entry.packed/2]^=1;
        reject(z);
    }
    reject(zip({{"0.DNG",original},{"manifest.xml",manifest("missing.DNG")}}));
    reject(zip({{"0.IIQ",original},{"manifest.xml",manifest("0.IIQ")}}));
    reject(zip({{"0.IIQ",bytes("II*\0")},{"manifest.xml",manifest("0.IIQ")}}));
    reject(zip({{"../0.DNG",original},{"manifest.xml",manifest("../0.DNG")}}));
    reject(zip({{"0.DNG",original},{"manifest.xml",index},{"manifest50.xml",manifest("1.DNG")}}));
    reject(zip({{"0.DNG",zip({{"0.DNG",original},{"manifest.xml",index}})},{"manifest.xml",index}}));
    auto z=zip({{"0.DNG",original},{"manifest.xml",index}});
    z[6]|=1;reject(z);
    z[6]=0;z[26]++;reject(z);
    z.resize(z.size()-6);reject(z);
}
}
int main()try{
    run();
    std::cout<<"RW2 pages, NEF levels, FP24 DNG, EIP sensor, orientation, viewer and thumbnails PASS\n";
}catch(const std::exception& e){
    std::cerr<<e.what()<<"\n";return 1;
}
