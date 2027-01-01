#pragma once
#include "build_architecture.hpp"
#include <cstdint>
#include <cstddef>
#if defined(CPV_ARM64)
#include "arch/arm64/neon.hpp"
#else
#include <emmintrin.h>
#endif

namespace cpv::raw::bayer_rows {
// Four same-phase sites per vector. Keep the scalar grouping and compare
// strict thresholds before selection. No reciprocal estimates or FMA.
#if defined(CPV_ARM64)
using V=float32x4_t;
using Mask=uint32x4_t;
inline V fill(float x){return vdupq_n_f32(x);}
inline V add(V a,V b){return vaddq_f32(a,b);}
inline V sub(V a,V b){return vsubq_f32(a,b);}
inline V mul(V a,V b){return vmulq_f32(a,b);}
inline V divide(V a,V b){return vdivq_f32(a,b);}
inline V magnitude(V a){return vabsq_f32(a);}
inline V clip(V a){return vminq_f32(vmaxq_f32(a,fill(0)),fill(1));}
inline Mask greater(V a,V b){return vcgtq_f32(a,b);}
inline Mask at_least(V a,V b){return vcgeq_f32(a,b);}
inline Mask both(Mask a,Mask b){return vandq_u32(a,b);}
inline Mask either(Mask a,Mask b){return vorrq_u32(a,b);}
inline V pick(Mask m,V a,V b){return vbslq_f32(m,a,b);}
inline bool any(Mask m){return vmaxvq_u32(m)!=0;}
inline void indices(unsigned* dst,V a,V b){
    uint32x4x2_t result;
    result.val[0]=vcvtq_u32_f32(a);
    result.val[1]=vcvtq_u32_f32(b);
    vst2q_u32(dst,result);
}
#else
using V=__m128;
using Mask=__m128;
inline V fill(float x){return _mm_set1_ps(x);}
inline V add(V a,V b){return _mm_add_ps(a,b);}
inline V sub(V a,V b){return _mm_sub_ps(a,b);}
inline V mul(V a,V b){return _mm_mul_ps(a,b);}
inline V divide(V a,V b){return _mm_div_ps(a,b);}
inline V magnitude(V a){return _mm_andnot_ps(fill(-0.f),a);}
inline V clip(V a){return _mm_min_ps(_mm_max_ps(a,fill(0)),fill(1));}
inline Mask greater(V a,V b){return _mm_cmpgt_ps(a,b);}
inline Mask at_least(V a,V b){return _mm_cmpge_ps(a,b);}
inline Mask both(Mask a,Mask b){return _mm_and_ps(a,b);}
inline Mask either(Mask a,Mask b){return _mm_or_ps(a,b);}
inline V pick(Mask m,V a,V b){return _mm_or_ps(_mm_and_ps(m,a),_mm_andnot_ps(m,b));}
inline bool any(Mask m){return _mm_movemask_ps(m)!=0;}
inline void indices(unsigned* dst,V a,V b){
    auto x=_mm_cvttps_epi32(a),y=_mm_cvttps_epi32(b);
    _mm_storeu_si128(reinterpret_cast<__m128i*>(dst),_mm_unpacklo_epi32(x,y));
    _mm_storeu_si128(reinterpret_cast<__m128i*>(dst+4),_mm_unpackhi_epi32(x,y));
}
#endif
struct Row{V left,center,right,next;};
inline Row read(const float* p){
#if defined(CPV_ARM64)
    auto a=vld2q_f32(p-1),b=vld2q_f32(p+1);
    return {a.val[0],a.val[1],b.val[0],b.val[1]};
#else
    auto a=_mm_loadu_ps(p-1),b=_mm_loadu_ps(p+3);
    auto c=_mm_loadu_ps(p+1),d=_mm_loadu_ps(p+5);
    return {_mm_shuffle_ps(a,b,0x88),_mm_shuffle_ps(a,b,0xdd),
            _mm_shuffle_ps(c,d,0x88),_mm_shuffle_ps(c,d,0xdd)};
#endif
}
inline V mean(V a,V b){return mul(add(a,b),fill(.5f));}
inline V diff(V a,V b){return magnitude(sub(a,b));}
inline V threshold(V a){return add(mul(a,fill(2)),fill(.002f));}
inline V directional(V a,V b,V c,V d,V h,V v,V fallback){
    return pick(greater(v,threshold(h)),mean(a,b),
                pick(greater(h,threshold(v)),mean(c,d),fallback));
}
inline V guided(Mask eligible,V a,V b,V ga,V gb,V center,V fallback){
    V delta=sub(gb,ga),slope=sub(b,a);
    auto use=both(eligible,both(at_least(magnitude(delta),fill(.02f)),greater(mul(slope,delta),fill(0))));
    if(!any(use))return fallback;
    V t=clip(divide(sub(center,ga),pick(use,delta,fill(1))));
    return pick(use,add(a,mul(slope,t)),fallback);
}
inline V green_site(V a,V b,V tl,V tr,V bl,V br,V center){
    V initial=mean(a,b);
    auto strong=greater(diff(a,b),fill(.01f));
    auto smooth=greater(diff(tl,tr),add(diff(tl,bl),diff(tr,br)));
    return guided(both(strong,smooth),a,b,mean(tl,bl),mean(tr,br),center,initial);
}
inline V transfer(const float* m,const V* rgb){
    auto v=add(add(mul(fill(m[0]),rgb[0]),mul(fill(m[1]),rgb[1])),mul(fill(m[2]),rgb[2]));
    return add(mul(clip(v),fill(16384)),fill(.5f));
}
// The caller supplies one measured halo sample on each side. A block
// with a clipped site takes the scalar highlight path when it is enabled.
template<unsigned C>
inline bool block(const float* top,const float* middle,const float* bottom,
                  bool recover,const float* matrix,const std::uint8_t* curve,
                  std::uint8_t* dst,std::ptrdiff_t stride){
    const Row b=read(middle);
    if(recover&&any(either(at_least(b.center,fill(1)),at_least(b.right,fill(1)))))return false;
    const Row a=read(top),d=read(bottom);
    V colour[3],green[3];
    colour[C]=b.center;
    V h=diff(b.left,b.right),v=diff(a.center,d.center);
    V iso=mul(add(add(add(b.left,b.right),a.center),d.center),fill(.25f));
    colour[1]=directional(b.left,b.right,a.center,d.center,h,v,iso);
    V diagonal=mul(add(add(add(a.left,a.right),d.left),d.right),fill(.25f));
    V other=directional(a.left,d.right,a.right,d.left,diff(a.left,d.right),diff(a.right,d.left),diagonal);
    auto across=greater(h,add(mul(v,fill(3)),fill(.02f)));
    auto along=greater(v,add(mul(h,fill(3)),fill(.02f)));
    if(any(either(across,along))){
        auto lo=pick(across,mean(a.left,d.left),mean(a.left,a.right));
        auto hi=pick(across,mean(a.right,d.right),mean(d.left,d.right));
        other=guided(either(across,along),lo,hi,pick(across,b.left,a.center),
                     pick(across,b.right,d.center),colour[1],other);
    }
    colour[2-C]=other;
    green[1]=b.right;
    green[C]=green_site(b.center,b.next,a.center,a.next,d.center,d.next,b.right);
    green[2-C]=green_site(a.right,d.right,a.center,d.center,a.next,d.next,b.right);
    // A channel reconstructed from clipped neighbours may also saturate.
    if(recover){
        auto hit=either(at_least(colour[1],fill(1)),at_least(other,fill(1)));
        if(any(either(hit,either(at_least(green[0],fill(1)),at_least(green[2],fill(1))))))return false;
    }
    unsigned index[3][8];
    for(unsigned k=0;k<3;++k)
        indices(index[k],transfer(matrix+3*k,colour),transfer(matrix+3*k,green));
    for(unsigned i=0;i<8;++i){
        auto p=dst+stride*i;
        p[0]=curve[index[2][i]];p[1]=curve[index[1][i]];p[2]=curve[index[0][i]];p[3]=255;
    }
    return true;
}
}
