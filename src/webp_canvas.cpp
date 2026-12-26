#include "webp_canvas.hpp"
#include <algorithm>
#include "build_architecture.hpp"
#ifdef CPV_AMD64
#include <emmintrin.h>
#endif
#include <cstring>
#include <bit>
#include <stdexcept>
namespace cpv {
namespace {
constexpr std::uint64_t budget=256u*1024u*1024u;
// Four opaque or transparent samples need no divisions. Use memcpy to
// avoid alignment and aliasing assumptions on x64 and arm64.
bool alpha_block(const std::uint8_t* p,std::uint64_t alpha) noexcept{
    std::uint64_t a,b;
    std::memcpy(&a,p,8);std::memcpy(&b,p+8,8);
    constexpr std::uint64_t mask=0xff000000ff000000ULL;
    return ((a^alpha)|(b^alpha))&mask ? false : true;
}
// WebPAnimDecoder-compatible fixed-point source-over on straight BGRA.
// Arithmetic compatibility reference (BSD libwebp, anim_decode.c);
// implementation uses byte channels and a single retained canvas.
void composite(std::uint8_t* dst,const std::uint8_t* src) noexcept{
    const unsigned a=src[3];
    if(a==0)return;
    if(a==255){std::copy_n(src,4,dst);return;}
    const unsigned remain=unsigned(dst[3])*(256-a)/256;
    const unsigned total=a+remain;
    const unsigned reciprocal=16777216u/total;
    for(unsigned c=0;c<3;++c){
        const unsigned weighted=unsigned(src[c])*a+unsigned(dst[c])*remain;
        dst[c]=static_cast<std::uint8_t>(std::uint64_t(weighted)*reciprocal/16777216u);
    }
    dst[3]=static_cast<std::uint8_t>(total);
}
void blend_row(std::uint8_t* dst,const std::uint8_t* src,unsigned n) noexcept{
    unsigned x=0;
#if defined(CPV_ARM64)
    for(;x+16<=n;x+=16){
        auto chunk=vld4q_u8(src+4*x);
        if(vminvq_u8(chunk.val[3])==255)vst4q_u8(dst+4*x,chunk);
        else if(vmaxvq_u8(chunk.val[3])!=0)
            for(unsigned j=x;j<x+16;++j)composite(dst+4*j,src+4*j);
    }
#elif defined(CPV_AMD64)
    // Sixteen pixels in uniformly opaque/clear spans. Mixed groups
    // retain the exact four-pixel path and the scalar WebP rounding.
    for(;x+16<=n;x+=16){
        auto p=reinterpret_cast<const __m128i*>(src+4*x);
        auto a=_mm_loadu_si128(p),b=_mm_loadu_si128(p+1);
        auto c=_mm_loadu_si128(p+2),d=_mm_loadu_si128(p+3);
        auto all=_mm_and_si128(_mm_and_si128(a,b),_mm_and_si128(c,d));
        if((_mm_movemask_epi8(_mm_cmpeq_epi8(all,_mm_set1_epi8(-1)))&0x8888)==0x8888){
            std::memcpy(dst+4*x,src+4*x,64);
            continue;
        }
        auto any=_mm_or_si128(_mm_or_si128(a,b),_mm_or_si128(c,d));
        if((_mm_movemask_epi8(_mm_cmpeq_epi8(any,_mm_setzero_si128()))&0x8888)==0x8888)continue;
        for(unsigned j=x;j<x+16;++j)composite(dst+4*j,src+4*j);
    }
    for(;x+4<=n;x+=4){
        auto v=_mm_loadu_si128(reinterpret_cast<const __m128i*>(src+4*x));
        auto a=_mm_srli_epi32(v,24);
        if(_mm_movemask_epi8(_mm_cmpeq_epi32(a,_mm_set1_epi32(255)))==65535)
            _mm_storeu_si128(reinterpret_cast<__m128i*>(dst+4*x),v);
        else if(_mm_movemask_epi8(_mm_cmpeq_epi32(a,_mm_setzero_si128()))!=65535)
            for(unsigned j=x;j<x+4;++j)composite(dst+4*j,src+4*j);
    }
#endif
    if constexpr(std::endian::native==std::endian::little){
        for(;x+4<=n;x+=4){
            if(alpha_block(src+4*x,~std::uint64_t{0}))std::memcpy(dst+4*x,src+4*x,16);
            else if(!alpha_block(src+4*x,0))
                for(unsigned j=x;j<x+4;++j)composite(dst+4*j,src+4*j);
        }
    }
    for(;x<n;++x)composite(dst+4*x,src+4*x);
}
}
WebpCanvas::WebpCanvas(unsigned w,unsigned h){
    if(!w||!h||std::uint64_t(w)*h>budget/4)throw std::runtime_error("WebP canvas geometry");
    canvas_={w,h,std::vector<std::uint8_t>(std::size_t(w)*h*4)};
}
void WebpCanvas::reset() noexcept{
    std::fill(canvas_.pixels.begin(),canvas_.pixels.end(),std::uint8_t{0});
    first_=true;pending_=false;independent_=false;x_=y_=w_=h_=0;
}
const Image& WebpCanvas::show(WebpAnimationFrame&& f){
    // A decoded full replacement can become the canvas directly. Partial
    // rectangles and blended frames still need the exact disposal path.
    if(f.x||f.y||f.image.width!=canvas_.width||f.image.height!=canvas_.height||
       f.image.pixels.size()!=canvas_.pixels.size()||
       !(first_||f.no_blend||!f.alpha_hint||
         (pending_&&(independent_||(w_==canvas_.width&&h_==canvas_.height)))))
        return show(static_cast<const WebpAnimationFrame&>(f));
    canvas_.pixels.swap(f.image.pixels);
    x_=y_=0;w_=canvas_.width;h_=canvas_.height;
    first_=false;independent_=true;pending_=f.dispose_background;
    return canvas_;
}
const Image& WebpCanvas::show(const WebpAnimationFrame& f){
    const unsigned w=f.image.width,h=f.image.height;
    if(!w||!h||f.x>canvas_.width||f.y>canvas_.height||
       w>canvas_.width-f.x||h>canvas_.height-f.y||
       f.image.pixels.size()!=std::size_t(w)*h*4)
        throw std::runtime_error("WebP canvas frame bounds");
    const bool full=w==canvas_.width&&h==canvas_.height;
    const bool fresh=first_||(full&&(f.no_blend||!f.alpha_hint))||
        (pending_&&(independent_||(w_==canvas_.width&&h_==canvas_.height)));
    // A full replacement overwrites every byte, including hidden RGB.
    if(fresh&&!full&&!first_)std::fill(canvas_.pixels.begin(),canvas_.pixels.end(),std::uint8_t{0});
    else if(!fresh&&pending_)for(unsigned y=0;y<h_;++y)
        std::fill_n(canvas_.pixels.data()+4*(std::size_t(y_+y)*canvas_.width+x_),
                    std::size_t(w_)*4,std::uint8_t{0});
    for(unsigned y=0;y<h;++y){
        const auto cy=f.y+y;
        auto* dst=canvas_.pixels.data()+4*(std::size_t(cy)*canvas_.width+f.x);
        const auto* src=f.image.pixels.data()+4*std::size_t(y)*w;
        if(fresh||f.no_blend){std::copy_n(src,std::size_t(w)*4,dst);continue;}
        // Split the row once at the disposed rectangle. Direct copying
        // preserves even the hidden RGB of fully transparent source pixels.
        unsigned left=w,right=w;
        if(pending_&&cy>=y_&&cy-y_<h_&&x_<f.x+w&&f.x<x_+w_){
            left=std::max(x_,f.x)-f.x;
            right=std::min(x_+w_,f.x+w)-f.x;
        }
        blend_row(dst,src,left);
        if(right>left)std::copy_n(src+4*left,4*(right-left),dst+4*left);
        if(right<w)blend_row(dst+4*right,src+4*right,w-right);
    }
    first_=false;independent_=fresh;pending_=f.dispose_background;
    x_=f.x;y_=f.y;w_=w;h_=h;
    return canvas_;
}
}
