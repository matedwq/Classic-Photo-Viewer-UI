#include "pixel_scalar.hpp"
#include "decode_policy.hpp"
#include "pixel_ops.hpp"
#include <immintrin.h>
#if defined(_MSC_VER)
#include <intrin.h>
#else
#include <cpuid.h>
#endif

namespace cpv::pixel_ops {
#include "adler_wide.inc"
namespace {
Features detect() noexcept{
    unsigned c=0,d=0,b=0,state=0,c7=0;
#if defined(_MSC_VER)
    int regs[4]{};
    __cpuid(regs,0);const int top=regs[0];
    if(top<1)return {};
    __cpuidex(regs,1,0);c=unsigned(regs[2]);d=unsigned(regs[3]);
    if(top>=7){__cpuidex(regs,7,0);b=unsigned(regs[1]);c7=unsigned(regs[2]);}
    if((c&0x1c000000u)==0x1c000000u)state=unsigned(_xgetbv(0));
#else
    unsigned a=0,unused=0,high=0;
    if(!__get_cpuid(1,&a,&unused,&c,&d))return {};
    if(__get_cpuid_max(0,nullptr)>=7)__cpuid_count(7,0,a,b,c7,high);
    if((c&0x1c000000u)==0x1c000000u)
        __asm__ volatile("xgetbv":"=a"(state),"=d"(unused):"c"(0));
#endif
    return capabilities(d,c,b,state,c7);
}
#if !defined(_MSC_VER)
__attribute__((target("ssse3"),noinline))
#else
__declspec(noinline)
#endif
void expand_blocks(const std::uint8_t* src,std::uint8_t* dst,std::size_t blocks,bool rgb) noexcept{
    const auto mask=rgb?_mm_setr_epi8(2,1,0,-1,5,4,3,-1,8,7,6,-1,11,10,9,-1):
                        _mm_setr_epi8(0,1,2,-1,3,4,5,-1,6,7,8,-1,9,10,11,-1);
    const auto opaque=_mm_set1_epi32(-16777216);
    for(;blocks;--blocks,src+=12,dst+=16){
        auto v=_mm_loadu_si128(reinterpret_cast<const __m128i*>(src));
        _mm_storeu_si128(reinterpret_cast<__m128i*>(dst),_mm_or_si128(opaque,_mm_shuffle_epi8(v,mask)));
    }
}
template<int Step>
std::size_t sub_blocks(const std::uint8_t* src,std::uint8_t* dst,std::size_t n) noexcept{
    auto carry=_mm_setzero_si128();
    std::size_t x=0;
    for(;x+16<=n;x+=16){
        // Calculate the in-block prefix independently. Only the final
        // addition depends on the previous block, even for 24-bit RGB.
        auto v=_mm_loadu_si128(reinterpret_cast<const __m128i*>(src+x));
        v=_mm_add_epi8(v,_mm_slli_si128(v,Step));
        if constexpr(Step<=4)v=_mm_add_epi8(v,_mm_slli_si128(v,Step*2));
        if constexpr(Step<=3)v=_mm_add_epi8(v,_mm_slli_si128(v,Step*4));
        if constexpr(Step==1)v=_mm_add_epi8(v,_mm_slli_si128(v,8));
        v=_mm_add_epi8(v,carry);
        if constexpr(Step==4)carry=_mm_shuffle_epi32(v,255);
        if constexpr(Step==8)carry=_mm_unpackhi_epi64(v,v);
        if constexpr(Step==2)carry=_mm_shuffle_epi32(_mm_shufflehi_epi16(v,255),255);
        if constexpr(Step==1)carry=_mm_set1_epi8(char(_mm_cvtsi128_si32(_mm_srli_si128(v,15))));
        if constexpr(Step==3){
            auto last=_mm_srli_si128(v,13);
            auto six=_mm_or_si128(last,_mm_slli_si128(last,3));
            auto twelve=_mm_or_si128(six,_mm_slli_si128(six,6));
            carry=_mm_or_si128(twelve,_mm_slli_si128(twelve,12));
        }
        _mm_storeu_si128(reinterpret_cast<__m128i*>(dst+x),v);
    }
    return x;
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
const Features& features() noexcept{
    static const auto f=detect();
    static const auto limited=[](){auto copy=f;copy.vnni=copy.avx512=false;return copy;}();
    static constexpr Features scalar_only{};
    if(decode_policy.scalar)return scalar_only;
    return decode_policy.disable512?limited:f;
}
#if !defined(_MSC_VER)
__attribute__((target("bmi2,sse4.1"),noinline))
#else
__declspec(noinline)
#endif
static void mono_blocks(const std::uint8_t* src,std::uint8_t* dst,std::size_t blocks) noexcept{
    // Spread one bit into each byte. Reverse PNG bit order and expand
    // four samples at a time. BMI2 does not require YMM register state.
    for(;blocks;--blocks,++src,dst+=32){
        auto bits=_pdep_u64(*src,0x0101010101010101ull)*255;
        auto v=_mm_shuffle_epi8(_mm_cvtsi64_si128(static_cast<long long>(bits)),
            _mm_setr_epi8(7,6,5,4,3,2,1,0,-1,-1,-1,-1,-1,-1,-1,-1));
        for(unsigned i=0;i<2;++i){
            auto rgb=_mm_mullo_epi32(_mm_cvtepu8_epi32(v),_mm_set1_epi32(0x010101));
            _mm_storeu_si128(reinterpret_cast<__m128i*>(dst+i*16),_mm_or_si128(rgb,_mm_set1_epi32(-16777216)));
            v=_mm_srli_si128(v,4);
        }
    }
}
#if !defined(_MSC_VER)
__attribute__((target("bmi2,avx2"),noinline))
#else
__declspec(noinline)
#endif
static void mono_wide(const std::uint8_t* src,std::uint8_t* dst,std::size_t blocks) noexcept {
    const auto reverse=_mm_setr_epi8(7,6,5,4,3,2,1,0,-1,-1,-1,-1,-1,-1,-1,-1);
    const auto opaque=_mm256_set1_epi32(-16777216);
    for(std::size_t i=0;i<blocks;++i){
        const auto bits=_pdep_u64(src[i],0x0101010101010101ull);
        const auto v=_mm_shuffle_epi8(_mm_cvtsi64_si128(static_cast<long long>(bits)),reverse);
        const auto mask=_mm256_sub_epi32(_mm256_setzero_si256(),_mm256_cvtepu8_epi32(v));
        _mm256_storeu_si256(reinterpret_cast<__m256i*>(dst+32*i),_mm256_or_si256(mask,opaque));
    }
}
void expand_mono(const std::uint8_t* src,std::uint8_t* dst,std::size_t n) noexcept{
    std::size_t x=0;
    const auto& cpu=features();
    if(cpu.bmi2&&cpu.sse41){
        if(cpu.avx2 && n>=64)mono_wide(src,dst,n/8);
        else mono_blocks(src,dst,n/8);
        x=n/8*8;
    }
    for(;x<n;++x){
        dst[4*x]=dst[4*x+1]=dst[4*x+2]=(src[x/8]&(128u>>(x%8)))?255:0;
        dst[4*x+3]=255;
    }
}
void expand24(const std::uint8_t* src,std::uint8_t* dst,std::size_t n,bool rgb) noexcept{
    // Leave at least two pixels after the last 12-byte block. The unaligned
    // 16-byte load must stay inside the row even without file padding.
    if(n>=6 && features().ssse3){
        const auto blocks=(n-2)/4;
        expand_blocks(src,dst,blocks,rgb);
        src+=12*blocks;dst+=16*blocks;n-=4*blocks;
    }
    for(;n;--n,src+=3,dst+=4){
        dst[0]=src[rgb?2:0];dst[1]=src[1];dst[2]=src[rgb?0:2];dst[3]=255;
    }
}
void sub_filter(const std::uint8_t* src,std::uint8_t* dst,std::size_t n,unsigned step) noexcept{
    std::size_t x=0;
    if(n>=16&&features().sse2)switch(step){
    case 1:x=sub_blocks<1>(src,dst,n);break;
    case 2:x=sub_blocks<2>(src,dst,n);break;
    case 3:x=sub_blocks<3>(src,dst,n);break;
    case 4:x=sub_blocks<4>(src,dst,n);break;
    case 8:x=sub_blocks<8>(src,dst,n);break;
    }
    for(;x<n;++x)dst[x]=std::uint8_t(src[x]+(x>=step?dst[x-step]:0));
}
Isa best() noexcept{
    const auto& f=features();
    const auto isa=f.avx512?Isa::avx512:f.avx2?Isa::avx2:f.ssse3?Isa::ssse3:Isa::scalar;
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
