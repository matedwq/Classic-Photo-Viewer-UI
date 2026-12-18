#include "pixel_ops.hpp"
#include <immintrin.h>
#if defined(_MSC_VER)
#include <intrin.h>
#else
#include <cpuid.h>
#endif

namespace cpv::pixel_ops {
namespace {
Isa detect() noexcept{
    unsigned c=0,b=0;
#if defined(_MSC_VER)
    int regs[4]{};
    __cpuid(regs,0);auto top=regs[0];
    __cpuidex(regs,1,0);c=unsigned(regs[2]);
#else
    unsigned a=0,d=0;
    auto top=__get_cpuid_max(0,nullptr);
    if(!__get_cpuid(1,&a,&b,&c,&d))return Isa::scalar;
#endif
    if(!(c&(1u<<9)))return Isa::scalar;
    if(top<7||(c&0x1c000000u)!=0x1c000000u)return Isa::ssse3;
#if defined(_MSC_VER)
    auto state=_xgetbv(0);
    __cpuidex(regs,7,0);b=unsigned(regs[1]);
#else
    unsigned state=0,high=0;
    __asm__ volatile("xgetbv":"=a"(state),"=d"(high):"c"(0));
    __cpuid_count(7,0,a,b,c,d);
#endif
    if((state&6)!=6||!(b&32))return Isa::ssse3;
    // XMM, YMM, opmask and both ZMM state components; F and BW.
    if((state&0xe6)==0xe6&&(b&0x40010000u)==0x40010000u)return Isa::avx512;
    return Isa::avx2;
}
void scalar(const std::uint8_t* s,std::uint8_t* d,std::size_t n,Op op) noexcept{
    const unsigned bg[]={249,243,238};
    for(;n;--n,s+=4,d+=4){
        if(op==Op::swap_rb){
            auto r=s[0];d[0]=s[2];d[1]=s[1];d[2]=r;d[3]=s[3];continue;
        }
        unsigned a=s[3];
        for(unsigned j=0;j<3;++j)
            d[j]=std::uint8_t((s[j]*a+(op==Op::white_canvas?bg[j]*(255-a):0)+127)/255);
        d[3]=op==Op::premultiply?std::uint8_t(a):255;
    }
}

#if !defined(_MSC_VER)
__attribute__((target("ssse3"),noinline))
#else
__declspec(noinline)
#endif
void ssse3(const std::uint8_t* s,std::uint8_t* d,std::size_t n,Op op) noexcept{
    using V=__m128i;
    const V zero=_mm_setzero_si128();
    const V alpha=_mm_set1_epi32(-16777216);
    const V bg=_mm_set1_epi32(0x00eef3f9);
    const V bias=_mm_set1_epi16(128);
    const V mask=_mm_set1_epi32(0x03030303);
    const V increment=_mm_set_epi32(0x0c0c0c0c,0x08080808,0x04040404,0);
    const V swizzle=_mm_add_epi8(increment,_mm_set1_epi32(0x03000102));
    const V broadcast=_mm_add_epi8(increment,mask);
    while(n>=4){
        auto v=_mm_loadu_si128(reinterpret_cast<const V*>(s));
        if(op==Op::swap_rb)v=_mm_shuffle_epi8(v,swizzle);
        else{
            auto a=_mm_shuffle_epi8(v,broadcast);
            v=_mm_or_si128(v,alpha);
            auto alo=_mm_unpacklo_epi8(a,zero);
            auto lo=_mm_mullo_epi16(_mm_unpacklo_epi8(v,zero),alo);
            if(op==Op::white_canvas)
                lo=_mm_add_epi16(lo,_mm_mullo_epi16(_mm_unpacklo_epi8(bg,zero),
                    _mm_sub_epi16(_mm_set1_epi16(255),alo)));
            lo=_mm_add_epi16(lo,bias);
            lo=_mm_srli_epi16(_mm_add_epi16(lo,_mm_srli_epi16(lo,8)),8);
            auto ahi=_mm_unpackhi_epi8(a,zero);
            auto hi=_mm_mullo_epi16(_mm_unpackhi_epi8(v,zero),ahi);
            if(op==Op::white_canvas)
                hi=_mm_add_epi16(hi,_mm_mullo_epi16(_mm_unpackhi_epi8(bg,zero),
                    _mm_sub_epi16(_mm_set1_epi16(255),ahi)));
            hi=_mm_add_epi16(hi,bias);
            hi=_mm_srli_epi16(_mm_add_epi16(hi,_mm_srli_epi16(hi,8)),8);
            v=_mm_packus_epi16(lo,hi);
            if(op!=Op::premultiply)v=_mm_or_si128(v,alpha);
        }
        _mm_storeu_si128(reinterpret_cast<V*>(d),v);
        s+=16;d+=16;n-=4;
    }
    scalar(s,d,n,op);
}

#if !defined(_MSC_VER)
__attribute__((target("avx2"),noinline))
#else
__declspec(noinline)
#endif
void avx2(const std::uint8_t* s,std::uint8_t* d,std::size_t n,Op op) noexcept{
    using V=__m256i;
    const V zero=_mm256_setzero_si256();
    const V alpha=_mm256_set1_epi32(-16777216);
    const V bg=_mm256_set1_epi32(0x00eef3f9);
    const V bias=_mm256_set1_epi16(128);
    const V mask=_mm256_set1_epi32(0x03030303);
    const V increment=_mm256_set_epi32(0x0c0c0c0c,0x08080808,0x04040404,0,0x0c0c0c0c,0x08080808,0x04040404,0);
    const V swizzle=_mm256_add_epi8(increment,_mm256_set1_epi32(0x03000102));
    const V broadcast=_mm256_add_epi8(increment,mask);
    while(n>=8){
        auto v=_mm256_loadu_si256(reinterpret_cast<const V*>(s));
        if(op==Op::swap_rb)v=_mm256_shuffle_epi8(v,swizzle);
        else{
            auto a=_mm256_shuffle_epi8(v,broadcast);
            v=_mm256_or_si256(v,alpha);
            auto alo=_mm256_unpacklo_epi8(a,zero);
            auto lo=_mm256_mullo_epi16(_mm256_unpacklo_epi8(v,zero),alo);
            if(op==Op::white_canvas)
                lo=_mm256_add_epi16(lo,_mm256_mullo_epi16(_mm256_unpacklo_epi8(bg,zero),
                    _mm256_sub_epi16(_mm256_set1_epi16(255),alo)));
            lo=_mm256_add_epi16(lo,bias);
            lo=_mm256_srli_epi16(_mm256_add_epi16(lo,_mm256_srli_epi16(lo,8)),8);
            auto ahi=_mm256_unpackhi_epi8(a,zero);
            auto hi=_mm256_mullo_epi16(_mm256_unpackhi_epi8(v,zero),ahi);
            if(op==Op::white_canvas)
                hi=_mm256_add_epi16(hi,_mm256_mullo_epi16(_mm256_unpackhi_epi8(bg,zero),
                    _mm256_sub_epi16(_mm256_set1_epi16(255),ahi)));
            hi=_mm256_add_epi16(hi,bias);
            hi=_mm256_srli_epi16(_mm256_add_epi16(hi,_mm256_srli_epi16(hi,8)),8);
            v=_mm256_packus_epi16(lo,hi);
            if(op!=Op::premultiply)v=_mm256_or_si256(v,alpha);
        }
        _mm256_storeu_si256(reinterpret_cast<V*>(d),v);
        s+=32;d+=32;n-=8;
    }
    scalar(s,d,n,op);
}

#if !defined(_MSC_VER)
__attribute__((target("avx512f,avx512bw"),noinline))
#else
__declspec(noinline)
#endif
void avx512(const std::uint8_t* s,std::uint8_t* d,std::size_t n,Op op) noexcept{
    using V=__m512i;
    const V zero=_mm512_setzero_si512();
    const V alpha=_mm512_set1_epi32(-16777216);
    const V bg=_mm512_set1_epi32(0x00eef3f9);
    const V bias=_mm512_set1_epi16(128);
    const V mask=_mm512_set1_epi32(0x03030303);
    const V increment=_mm512_set_epi32(0x0c0c0c0c,0x08080808,0x04040404,0,0x0c0c0c0c,0x08080808,0x04040404,0,0x0c0c0c0c,0x08080808,0x04040404,0,0x0c0c0c0c,0x08080808,0x04040404,0);
    const V swizzle=_mm512_add_epi8(increment,_mm512_set1_epi32(0x03000102));
    const V broadcast=_mm512_add_epi8(increment,mask);
    while(n>=16){
        auto v=_mm512_loadu_si512(reinterpret_cast<const V*>(s));
        if(op==Op::swap_rb)v=_mm512_shuffle_epi8(v,swizzle);
        else{
            auto a=_mm512_shuffle_epi8(v,broadcast);
            v=_mm512_or_si512(v,alpha);
            auto alo=_mm512_unpacklo_epi8(a,zero);
            auto lo=_mm512_mullo_epi16(_mm512_unpacklo_epi8(v,zero),alo);
            if(op==Op::white_canvas)
                lo=_mm512_add_epi16(lo,_mm512_mullo_epi16(_mm512_unpacklo_epi8(bg,zero),
                    _mm512_sub_epi16(_mm512_set1_epi16(255),alo)));
            lo=_mm512_add_epi16(lo,bias);
            lo=_mm512_srli_epi16(_mm512_add_epi16(lo,_mm512_srli_epi16(lo,8)),8);
            auto ahi=_mm512_unpackhi_epi8(a,zero);
            auto hi=_mm512_mullo_epi16(_mm512_unpackhi_epi8(v,zero),ahi);
            if(op==Op::white_canvas)
                hi=_mm512_add_epi16(hi,_mm512_mullo_epi16(_mm512_unpackhi_epi8(bg,zero),
                    _mm512_sub_epi16(_mm512_set1_epi16(255),ahi)));
            hi=_mm512_add_epi16(hi,bias);
            hi=_mm512_srli_epi16(_mm512_add_epi16(hi,_mm512_srli_epi16(hi,8)),8);
            v=_mm512_packus_epi16(lo,hi);
            if(op!=Op::premultiply)v=_mm512_or_si512(v,alpha);
        }
        _mm512_storeu_si512(reinterpret_cast<V*>(d),v);
        s+=64;d+=64;n-=16;
    }
    scalar(s,d,n,op);
}
}
Isa best() noexcept{
    static const auto isa=detect();
    return isa;
}
void convert(const std::uint8_t* src,std::uint8_t* dst,std::size_t n,Op op,Isa isa) noexcept{
    if(isa>best())isa=best();
    switch(isa){
    case Isa::avx512:return avx512(src,dst,n,op);
    case Isa::avx2:return avx2(src,dst,n,op);
    case Isa::ssse3:return ssse3(src,dst,n,op);
    default:return scalar(src,dst,n,op);
    }
}
}
