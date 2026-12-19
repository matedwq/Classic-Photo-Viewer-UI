#include "jxl.hpp"
#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#ifndef CPV_JXL_CORE_ONLY
#include "image_decode.hpp"
#include "image_properties.hpp"
#include "thumbnail_decode.hpp"
#endif
using namespace cpv;
using Buffer=std::vector<std::uint8_t>;
void check(bool v){if(!v)throw std::runtime_error("JXL test mismatch");}
void reject(const Buffer& x){
    try{decode_jxl(x);}catch(const std::exception&){return;}
    throw std::runtime_error("Invalid JPEG XL file accepted");
}
int main(){
    // Test-only 7x4 images encoded by FFmpeg/libjxl 0.11.2, effort 7.
    const Buffer lossless{255,10,24,80,16,9,8,4,1,0,16,1,75,24,147,142,131,131,9,17,5,174,49,54,134,49,140,49,24,53,106,3,14,209,24,123,129,216,0,206,66,134,1,46,182,77,214,178,145,216,106,253,132,133,70,237,234,16,148,94,10,174,170,159,249,253,49,131,31,55,141,65,172,203,14,9,3,244,145,1};
    const Buffer noisy{255,10,24,208,1,0,45,136,2,0,32,2,181,159,32,0,0,21,42,163,140,27,188,156,235,249,242,67,135,197,180,141,235,12,109,181,109,97,9,99,179,189,48,72,72,56,131,141,203,109,184,57,45,210,13,155,18,84,72,129,20,216,70,171,74,98,84,180,42,90,138,253,1,32,3,157,191,255,97,159,184,47,208,76,61,148,158,45,162,148,60,135,193,116,113,160,83,46,112,76,189,13,33,210,132,153,46,135,79,65,117,200,6,115,60,113,209,219,226,150,200,3,208,151,159,188,49,246,85,117,20,8,61,91,25,170,199,10,182,100,224,4,67,117,158,1,48,3};
    const Buffer expected{29,48,232,180,129,86,209,250,66,76,112,130,249,110,170,209,72,85,130,119,23,0,187,221,182,132,245,212,47,30,88,85,0,26,13,27,93,45,210,67,0,210,249,102,178,16,180,41,200,126,197,242,218,183,243,243,246,218,0,95,240,92,79,0,255,29,93,130,87,84,91,137,0,69,187,176,0,99,78,203,89,25,110,89};
    // Three floating-point RGB samples in sRGB transfer, encoded with cjxl 0.11.2.
    const Buffer fp32{255,10,0,0,4,144,131,4,8,4,1,0,172,0,75,18,165,66,133,36,218,206,24,112,131,248,248,98,77,0,0,0,244,1,0,0,0,0,0,124,255,255,191,255,255,255,5,0,0,240,253,255,127,255,255,127,14};
    const Buffer rounded{255,128,0,255,191,32,64,255,0,0,255,255};
    check(decode_jxl(fp32).pixels==rounded);
    auto image=decode_jxl(lossless);
    check(image.width==7&&image.height==4&&image.pixels.size()==112);
    for(unsigned i=0;i<28;++i){
        const auto x=i%7,y=i/7;
        auto p=image.pixels.data()+4*i;
        check(p[0]==x+y&&p[1]==y&&p[2]==x&&p[3]==255);
    }
    auto lossy=decode_jxl(noisy);
    check(lossy.width==7&&lossy.height==4&&lossy.pixels.size()==112);
    for(unsigned i=0;i<84;++i)check(std::abs(int(lossy.pixels[i/3*4+2-i%3])-expected[i])<=1);
    Buffer box{0,0,0,12,74,88,76,32,13,10,135,10,0,0,0,20,102,116,121,112,106,120,108,32,0,0,0,0,106,120,108,32};
    Buffer whole=box;whole.insert(whole.end(),{0,0,0,0,106,120,108,99});
    whole.insert(whole.end(),lossless.begin(),lossless.end());
    check(decode_jxl(whole).pixels==image.pixels);
    for(unsigned i=0;i<2;i++){
        box.insert(box.end(),{0,0,0,52,106,120,108,112,uint8_t(i*128),0,0,uint8_t(i)});
        box.insert(box.end(),lossless.begin()+40*i,lossless.begin()+40*(i+1));
    }
    check(decode_jxl(box).pixels==image.pixels);
    for(const auto* input:{&fp32,&lossless,&noisy,static_cast<const Buffer*>(&box),static_cast<const Buffer*>(&whole)})
        for(size_t i=0;i<input->size();i++)reject(Buffer(input->begin(),input->begin()+i));
    box[43]=1;reject(box);
    auto copy=lossless;copy.push_back(0);reject(copy);
#ifndef CPV_JXL_CORE_ONLY
    check(decode_thumbnail(fp32,8).bitmap.pixels==rounded);
    check(decode_image(whole).pixels==image.pixels);
    auto thumbnail=decode_thumbnail(whole,8);
    check(thumbnail.info.format=="JPEG XL"&&thumbnail.bitmap.pixels==image.pixels);
    auto props=inspect_image_properties(whole,{},7,4).copy_all();
    check(props.find("JPEG XL")!=std::string::npos&&props.find("Modular")!=std::string::npos);
#endif
    std::cout<<"JPEG XL pixels, containers, section lengths and truncated prefixes PASS\n";
}
