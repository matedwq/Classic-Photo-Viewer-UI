#pragma once
#include "../../decode_policy.hpp"
#include <emmintrin.h>
#include <cstdint>
#include <cstring>

namespace cpv::pixel_ops {
// Keep BGR and BGRX packed, including across vector boundaries. Between
// the fractional edges there are at most 255 rows, so each intermediate
// lane fits uint16_t. Expand *before* adding the weighted contributions.
template<unsigned Step>
inline void vertical_sums(const std::uint8_t* row,std::size_t stride,unsigned width,
                          unsigned last,unsigned top,unsigned bottom,unsigned middle,unsigned* out) noexcept{
    const auto zero=_mm_setzero_si128();
    unsigned x=0;
    for(;x+16<=width*Step;x+=16){
        auto load=[&](unsigned j){return _mm_loadu_si128(reinterpret_cast<const __m128i*>(row+j*stride+x));};
        auto lo=zero,hi=zero;
        for(unsigned j=1;j<last;++j){
            const auto v=load(j);
            lo=_mm_add_epi16(lo,_mm_unpacklo_epi8(v,zero));
            hi=_mm_add_epi16(hi,_mm_unpackhi_epi8(v,zero));
        }
        auto store=[&](unsigned* dst,__m128i first,__m128i mid,__m128i end){
            auto a=zero,b=zero;
            auto add=[&](__m128i v,unsigned weight){
                auto k=_mm_set1_epi16(static_cast<short>(weight));
                auto l=_mm_mullo_epi16(v,k),h=_mm_mulhi_epu16(v,k);
                a=_mm_add_epi32(a,_mm_unpacklo_epi16(l,h));
                b=_mm_add_epi32(b,_mm_unpackhi_epi16(l,h));
            };
            add(first,top);add(mid,middle);add(end,bottom);
            _mm_storeu_si128(reinterpret_cast<__m128i*>(dst),a);
            _mm_storeu_si128(reinterpret_cast<__m128i*>(dst+4),b);
        };
        auto a=load(0),b=load(last);
        store(out+x,_mm_unpacklo_epi8(a,zero),lo,_mm_unpacklo_epi8(b,zero));
        store(out+x+8,_mm_unpackhi_epi8(a,zero),hi,_mm_unpackhi_epi8(b,zero));
    }
    for(;x<width*Step;++x){
        unsigned sum=0;
        for(unsigned j=1;j<last;++j)sum+=row[j*stride+x];
        out[x]=row[x]*top+sum*middle+row[last*stride+x]*bottom;
    }
}

// Interior samples have unit weights. Keep four 32-bit totals per lane.
// Load a 24-bit group as exactly 8+4 bytes, including at the end of a row.
template<unsigned Step,bool Alpha>
inline unsigned accumulate_row(const std::uint8_t* row,unsigned x,unsigned end,unsigned* sum) noexcept{
    static_assert(Step==4||(Step==3&&!Alpha));
    if(end<=x||end-x<8||decode_policy.scalar)return x;
    auto total=_mm_setzero_si128();
    const auto zero=_mm_setzero_si128();
    do{
        const auto* p=row+Step*x;
        __m128i bytes;
        if constexpr(Step==4)bytes=_mm_loadu_si128(reinterpret_cast<const __m128i*>(p));
        else{
            int high;
            std::memcpy(&high,p+8,4);
            auto src=_mm_unpacklo_epi64(_mm_loadl_epi64(reinterpret_cast<const __m128i*>(p)),_mm_cvtsi32_si128(high));
            const auto mask=_mm_set_epi32(0,0,0,0xffffff);
            auto part=[&](__m128i a){return _mm_and_si128(mask,a);};
            bytes=_mm_unpacklo_epi64(_mm_unpacklo_epi32(part(src),part(_mm_srli_si128(src,3))),
                                    _mm_unpacklo_epi32(part(_mm_srli_si128(src,6)),part(_mm_srli_si128(src,9))));
        }
        auto low=_mm_unpacklo_epi8(bytes,zero),high=_mm_unpackhi_epi8(bytes,zero);
        __m128i pairs;
        if constexpr(Alpha){
            const auto keep=_mm_set_epi16(0,-1,-1,-1,0,-1,-1,-1);
            const auto unit=_mm_set_epi16(1,0,0,0,1,0,0,0);
            auto products=[&](__m128i v){
                auto factors=_mm_shufflehi_epi16(_mm_shufflelo_epi16(v,255),255);
                return _mm_mullo_epi16(_mm_or_si128(_mm_and_si128(factors,keep),unit),v);
            };
            auto a=products(low),b=products(high);
            pairs=_mm_add_epi32(_mm_add_epi32(_mm_unpacklo_epi16(a,zero),_mm_unpackhi_epi16(a,zero)),
                                _mm_add_epi32(_mm_unpacklo_epi16(b,zero),_mm_unpackhi_epi16(b,zero)));
        }else{
            auto half=_mm_add_epi16(low,high);
            pairs=_mm_unpacklo_epi16(_mm_add_epi16(half,_mm_srli_si128(half,8)),zero);
        }
        total=_mm_add_epi32(total,pairs);
        x+=4;
    }while(end-x>=4);
    alignas(16) unsigned lanes[4];
    _mm_store_si128(reinterpret_cast<__m128i*>(lanes),total);
    for(unsigned k=0;k<(Alpha?4u:3u);++k)sum[k]+=lanes[k];
    return x;
}
}
