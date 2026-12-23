#include "jpeg_idct.hpp"
#include <immintrin.h>
namespace cpv::jpeg_idct {
// Separate AVX2 translation unit. Each vector lane represents a distinct
// output x. Preserve the scalar accumulation order; no FMA contraction.
// A common quantized block contains only the top-left 4x4 frequencies.
// Test the entire remaining L-shaped area, including all sign bits. Omitting
// exact zeros preserves the scalar accumulation order and half-way rounding.
static inline bool low_band(const Block& c){
    auto load=[&](unsigned n){return _mm256_loadu_si256(reinterpret_cast<const __m256i*>(c.data()+n));};
    auto right=_mm256_or_si256(_mm256_or_si256(load(0),load(8)),_mm256_or_si256(load(16),load(24)));
    auto below=_mm256_or_si256(_mm256_or_si256(load(32),load(40)),_mm256_or_si256(load(48),load(56)));
    auto high=_mm256_or_si256(below,_mm256_blend_epi32(_mm256_setzero_si256(),right,0xf0));
    return _mm256_testz_si256(high,high)!=0;
}
template<unsigned N>
static Samples project256(const Block& c,const Basis& a){
    alignas(32) double tmp[8][8]{};
    for(unsigned v=0;v<N;++v){
        auto lo=_mm256_setzero_pd(),hi=_mm256_setzero_pd();
        for(unsigned u=0;u<N;++u){
            auto coeff=_mm256_set1_pd(static_cast<double>(c[v*8+u]));
            lo=_mm256_add_pd(lo,_mm256_mul_pd(_mm256_loadu_pd(a[u].data()),coeff));
            hi=_mm256_add_pd(hi,_mm256_mul_pd(_mm256_loadu_pd(a[u].data()+4),coeff));
        }
        _mm256_store_pd(tmp[v],lo);_mm256_store_pd(tmp[v]+4,hi);
    }
    Samples result{};
    const auto zero=_mm256_setzero_pd(),max=_mm256_set1_pd(255.0);
    const auto quarter=_mm256_set1_pd(0.25),bias=_mm256_set1_pd(128.0),half=_mm256_set1_pd(0.5);
    for(unsigned y=0;y<8;++y){
        auto lo=zero,hi=zero;
        for(unsigned v=0;v<N;++v){
            auto coeff=_mm256_set1_pd(a[v][y]);
            lo=_mm256_add_pd(lo,_mm256_mul_pd(coeff,_mm256_load_pd(tmp[v])));
            hi=_mm256_add_pd(hi,_mm256_mul_pd(coeff,_mm256_load_pd(tmp[v]+4)));
        }
        auto round=[&](__m256d x){
            x=_mm256_add_pd(bias,_mm256_mul_pd(x,quarter));
            x=_mm256_min_pd(max,_mm256_max_pd(zero,x));
            // Use integer truncation after adding half. For nonnegative
            // samples, handle a rounded-up half boundary by exact comparison.
            auto truncated=_mm256_cvttpd_epi32(x);
            auto frac=_mm256_sub_pd(x,_mm256_cvtepi32_pd(truncated));
            auto mask=_mm256_cmp_pd(frac,half,_CMP_GE_OQ);
            auto inc=_mm256_cvttpd_epi32(_mm256_and_pd(mask,_mm256_set1_pd(1.0)));
            return _mm_add_epi32(truncated,inc);
        };
        auto ints=_mm256_inserti128_si256(_mm256_castsi128_si256(round(lo)),round(hi),1);
        alignas(32) int row[8];_mm256_store_si256(reinterpret_cast<__m256i*>(row),ints);
        for(unsigned x=0;x<8;++x)result[y*8+x]=static_cast<std::uint8_t>(row[x]);
    }
    _mm256_zeroupper();return result;
}
Samples avx2_kernel(const Block& c,const Basis& a){
    return low_band(c)?project256<4>(c,a):project256<8>(c,a);
}
}

namespace cpv::jpeg_idct {
// Each vector holds one complete row. Keep the two passes and rounding
// identical to the precise AVX2 path, including near half-integer inputs.
template<unsigned N>
#if defined(_MSC_VER)
__declspec(noinline)
#else
__attribute__((target("avx512f,avx512bw"),noinline))
#endif
static Samples project512(const Block& c,const Basis& a){
    __m512d tmp[8];
    for(unsigned v=0;v<N;++v){
        auto sum=_mm512_setzero_pd();
        for(unsigned u=0;u<N;++u){
            auto coeff=_mm512_set1_pd(static_cast<double>(c[v*8+u]));
            sum=_mm512_add_pd(sum,_mm512_mul_pd(_mm512_loadu_pd(a[u].data()),coeff));
        }
        tmp[v]=sum;
    }
    Samples result{};
    for(unsigned y=0;y<8;++y){
        auto x=_mm512_setzero_pd();
        for(unsigned v=0;v<N;++v)x=_mm512_add_pd(x,_mm512_mul_pd(tmp[v],_mm512_set1_pd(a[v][y])));
        x=_mm512_add_pd(_mm512_set1_pd(128.),_mm512_mul_pd(x,_mm512_set1_pd(.25)));
        x=_mm512_min_pd(_mm512_set1_pd(255.),_mm512_max_pd(_mm512_setzero_pd(),x));
        auto truncated=_mm512_cvttpd_epi32(x);
        auto frac=_mm512_sub_pd(x,_mm512_cvtepi32_pd(truncated));
        auto up=_mm512_cmp_pd_mask(frac,_mm512_set1_pd(.5),_CMP_GE_OQ);
        auto rounded=_mm512_cvttpd_epi32(_mm512_mask_add_pd(_mm512_cvtepi32_pd(truncated),up,_mm512_cvtepi32_pd(truncated),_mm512_set1_pd(1.)));
        auto words=_mm_packus_epi32(_mm256_castsi256_si128(rounded),_mm256_extracti128_si256(rounded,1));
        _mm_storel_epi64(reinterpret_cast<__m128i*>(result.data()+8*y),_mm_packus_epi16(words,words));
    }
    _mm256_zeroupper();return result;
}
Samples avx512_kernel(const Block& c,const Basis& a){
    return low_band(c)?project512<4>(c,a):project512<8>(c,a);
}
}
