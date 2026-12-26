// Check every 8-bit Y, Cb, Cr triple on both native and scalar paths.
#include "decode_policy.hpp"
#include "jpeg_color.hpp"
#include "pixel_ops.hpp"
#include "jpeg_idct.hpp"
#include "webp_vp8.hpp"
#include <algorithm>
#include <array>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace {
using namespace cpv;
using Byte=std::uint8_t;
void jpeg(){
    constexpr unsigned n=65536;
    std::vector<Byte> y(n),u(n),v(n),before(n*4),after(n*4);
    for(unsigned i=0;i<n;++i){y[i]=Byte(i);u[i]=Byte(i>>8);}
    for(unsigned k=0;k<256;++k){
        std::fill(v.begin(),v.end(),Byte(k));
        jpeg_color::scalar(y.data(),u.data(),v.data(),before.data(),n);
        jpeg_color::convert(y.data(),u.data(),v.data(),after.data(),n);
        if(before!=after)throw std::runtime_error("JPEG colour conversion");
    }
    for(unsigned seed=1;seed<=1024;++seed){
        jpeg_idct::Block block{};
        block[0]=int(seed)-512;
        block[1]=int(seed%53)-26;
        block[8]=int(seed%23)-11;
        block[9]=int(seed%17)-8;
        if(seed%2)block[seed%64]=-17;
        if(jpeg_idct::scalar(block)!=jpeg_idct::transform(block))
            throw std::runtime_error("JPEG sparse transform");
    }
}
void webp(){
    // The middle two rows of each four-row band have exact chroma.
    // Its boundaries and the odd final column exercise interpolation.
    constexpr unsigned w=259,h=1024,cw=(w+1)/2;
    Vp8Yuv p{{w,h,w,h,std::vector<Byte>(w*h)},
             {cw,h/2,cw,h/2,std::vector<Byte>(cw*h/2)},
             {cw,h/2,cw,h/2,std::vector<Byte>(cw*h/2)}};
    for(unsigned i=0;i<w*h;++i)p.y.pixels[i]=Byte(i%w);
    for(unsigned i=0;i<cw*h/2;++i)p.v.pixels[i]=Byte(i/cw/2);
    for(unsigned u=0;u<256;++u){
        std::fill(p.u.pixels.begin(),p.u.pixels.end(),Byte(u));
        auto image=vp8_to_bgra(p);
        ScopedDecodePolicy scope({true,true,false});
        if(image.pixels!=vp8_to_bgra(p).pixels)throw std::runtime_error("WebP colour conversion");
    }
}
}
int main()try{
    jpeg();webp();
#ifdef CPV_ARM64
    for(unsigned step:{3u,4u})for(unsigned w=1;w<=259;++w){
        std::vector<Byte> bytes(w*step),row(bytes.size()),dst(w*4),reference(bytes.size());
        for(unsigned i=0;i<bytes.size();++i){
            bytes[i]=Byte(i*199+w);
            reference[i]=Byte(bytes[i]+(i>=step?reference[i-step]:0));
        }
        pixel_ops::png_sub_bgra(bytes.data(),row.data(),dst.data(),row.size(),step);
        if(row!=reference)throw std::runtime_error("PNG Sub row");
        for(unsigned i=0;i<w;++i)for(unsigned c=0;c<4;++c){
            const auto expected=c==3?(step==3?255:row[i*step+3]):row[i*step+2-c];
            if(dst[4*i+c]!=expected)throw std::runtime_error("PNG Sub surface");
        }
    }
#endif
    std::cout<<"All 16777216 triples passed for both JPEG and VP8\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
