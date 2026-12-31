#include "apng_canvas.hpp"
#include "asset_pack.hpp"
#include <algorithm>
#include "build_architecture.hpp"
#ifdef CPV_AMD64
#include <emmintrin.h>
#elif defined(CPV_ARM64)
#include "arch/arm64/neon.hpp"
#endif
#include <stdexcept>
#include <utility>
namespace cpv {
namespace {
using Byte=std::uint8_t;
void over(Byte* d,const Byte* s) noexcept{
    const unsigned sa=s[3],da=d[3];
    if(!sa)return;
    if(sa==255||!da){std::copy_n(s,4,d);return;}
    if(da==255){
        for(unsigned k=0;k<3;++k)d[k]=Byte((s[k]*sa+d[k]*(255-sa)+127)/255);
        return;
    }
    const unsigned sw=sa*255,dw=da*(255-sa),den=sw+dw;
    for(unsigned k=0;k<3;++k)d[k]=static_cast<Byte>((unsigned(s[k])*sw+unsigned(d[k])*dw+den/2)/den);
    d[3]=static_cast<Byte>((den+127)/255);
}
}
ApngCanvas::ApngCanvas(std::uint32_t w,std::uint32_t h){
    if(!w||!h||std::uint64_t(w)*h>pack::limit/4)throw std::runtime_error("APNG canvas dimensions");
    canvas_={w,h,std::vector<Byte>(std::size_t(w)*h*4)};
}
void ApngCanvas::dispose() noexcept{
    if(pending_!=ApngDispose::none){
        for(std::uint32_t y=0;y<h_;++y){
            auto* row=canvas_.pixels.data()+(std::size_t(y_+y)*canvas_.width+x_)*4;
            if(pending_==ApngDispose::background)std::fill_n(row,std::size_t(w_)*4,Byte{0});
            else std::copy_n(previous_.data()+std::size_t(y)*w_*4,std::size_t(w_)*4,row);
        }
    }
    pending_=ApngDispose::none;previous_.clear();
}
void ApngCanvas::reset() noexcept{
    std::fill(canvas_.pixels.begin(),canvas_.pixels.end(),Byte{0});
    pending_=ApngDispose::none;previous_.clear();x_=y_=w_=h_=0;
}
const Image& ApngCanvas::show(const ApngFrame& f){
    const auto w=f.image.width,h=f.image.height;
    if(!w||!h||f.x>canvas_.width||f.y>canvas_.height||w>canvas_.width-f.x||h>canvas_.height-f.y||
       f.image.pixels.size()!=std::size_t(w)*h*4||
       static_cast<unsigned>(f.dispose)>2||static_cast<unsigned>(f.blend)>1)
        throw std::runtime_error("APNG canvas frame");
    // Reserve new PREVIOUS storage before changing visible state. Only the
    // affected rectangle is saved, not an additional full canvas per frame.
    const auto saved=f.dispose==ApngDispose::previous?std::size_t(w)*h*4:0;
    if(!saved&&f.blend==ApngBlend::source&&w==canvas_.width&&h==canvas_.height){
        // SOURCE replaces even hidden RGB. No stale rectangle survives.
        previous_.clear();
        std::copy(f.image.pixels.begin(),f.image.pixels.end(),canvas_.pixels.begin());
        pending_=f.dispose;x_=y_=0;w_=w;h_=h;
        return canvas_;
    }
    previous_.reserve(saved);
    const bool same=saved && pending_==ApngDispose::previous &&
        x_==f.x && y_==f.y && w_==w && h_==h;
    // Two consecutive PREVIOUS rectangles have the same underlying
    // pixels. SOURCE overwrites every byte, so neither copy is needed.
    if(!same)dispose();
    // Spanning rows share the same stride. Save the original only once,
    // then copy the whole patch in a single operation, including hidden RGB.
    if(saved && f.blend==ApngBlend::source && w==canvas_.width){
        auto first=canvas_.pixels.begin()+std::size_t(f.y)*w*4;
        if(!same)previous_.assign(first,first+saved);
        std::copy(f.image.pixels.begin(),f.image.pixels.end(),first);
        x_=0;y_=f.y;w_=w;h_=h;pending_=f.dispose;
        return canvas_;
    }
    previous_.resize(saved);
    for(std::uint32_t y=0;y<h;++y){
        auto* dst=canvas_.pixels.data()+(std::size_t(f.y+y)*canvas_.width+f.x)*4;
        const auto* src=f.image.pixels.data()+std::size_t(y)*w*4;
        if(saved){
            auto* background=previous_.data()+std::size_t(y)*w*4;
            if(!same)std::copy_n(dst,std::size_t(w)*4,background);
            else if(f.blend==ApngBlend::over)std::copy_n(background,std::size_t(w)*4,dst);
        }
        if(f.blend==ApngBlend::source)std::copy_n(src,std::size_t(w)*4,dst);
        else{
            // Skip transparent spans and copy opaque spans. Mixed
            // blocks retain the exact straight-alpha source-over rules.
            unsigned x=0;
#if defined(CPV_ARM64)
            // Test opaque and empty runs in interleaved form before
            // paying for a channel transpose. Include all four alpha lanes.
#if defined(__APPLE__)
            for(;x+16<=w;x+=16){
                auto p=src+4*x;
                auto a=vld1q_u8(p),b=vld1q_u8(p+16),c=vld1q_u8(p+32),d=vld1q_u8(p+48);
                auto all=vandq_u8(vandq_u8(a,b),vandq_u8(c,d));
                if(vminvq_u32(vreinterpretq_u32_u8(all))>=0xff000000u){
                    auto out=dst+4*x;
                    vst1q_u8(out,a);vst1q_u8(out+16,b);vst1q_u8(out+32,c);vst1q_u8(out+48,d);
                    continue;
                }
                auto any=vorrq_u8(vorrq_u8(a,b),vorrq_u8(c,d));
                if(vmaxvq_u32(vreinterpretq_u32_u8(any))>=0x01000000u)break;
            }
#endif
            for(;x+16<=w;x+=16){
                auto chunk=vld4q_u8(src+4*x);
                if(vminvq_u8(chunk.val[3])==255)vst4q_u8(dst+4*x,chunk);
                else if(vmaxvq_u8(chunk.val[3])!=0){
                    auto under=vld4q_u8(dst+4*x);
                    if(vminvq_u8(under.val[3])!=255){
                        for(unsigned j=x;j<x+16;++j)over(dst+4*j,src+4*j);
                        continue;
                    }
                    // Straight alpha over an opaque canvas. For 0..65025
                    // this rounded division by 255 is exact, even at ties.
                    auto mix=[](uint8x8_t a,uint8x8_t b,uint8x8_t alpha){
                        auto t=vmlal_u8(vmull_u8(a,alpha),b,vmvn_u8(alpha));
                        t=vaddq_u16(t,vdupq_n_u16(128));
                        return vshrn_n_u16(vaddq_u16(t,vshrq_n_u16(t,8)),8);
                    };
                    for(unsigned k=0;k<3;++k){
                        const auto a=chunk.val[k],b=under.val[k],alpha=chunk.val[3];
                        under.val[k]=vcombine_u8(mix(vget_low_u8(a),vget_low_u8(b),vget_low_u8(alpha)),
                                                mix(vget_high_u8(a),vget_high_u8(b),vget_high_u8(alpha)));
                    }
                    vst4q_u8(dst+4*x,under);
                }
            }
#elif defined(CPV_AMD64)
            for(;x+4<=w;x+=4){
                auto v=_mm_loadu_si128(reinterpret_cast<const __m128i*>(src+4*x));
                auto a=_mm_srli_epi32(v,24);
                if(_mm_movemask_epi8(_mm_cmpeq_epi32(a,_mm_set1_epi32(255)))==65535)
                    _mm_storeu_si128(reinterpret_cast<__m128i*>(dst+4*x),v);
                else if(_mm_movemask_epi8(_mm_cmpeq_epi32(a,_mm_setzero_si128()))!=65535)
                    for(unsigned j=x;j<x+4;++j)over(dst+4*j,src+4*j);
            }
#endif
            while(x<w){
                const auto begin=x;
                while(x<w&&src[4*x+3]==255)++x;
                if(x!=begin)std::copy_n(src+4*begin,4*(x-begin),dst+4*begin);
                if(x<w){over(dst+4*x,src+4*x);++x;}
            }
        }
    }
    x_=f.x;y_=f.y;w_=w;h_=h;pending_=f.dispose;
    return canvas_;
}
}
