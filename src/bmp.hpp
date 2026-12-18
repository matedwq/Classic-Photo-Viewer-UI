#pragma once
#include "build_architecture.hpp"
#include <cstdint>
#include <span>
#include <vector>
#include <emmintrin.h>
namespace cpv {
struct Image {
    std::uint32_t width{}, height{};
    // Top-down straight BGRA. BI_RGB is opaque. Explicit bitfield alpha is preserved.
    std::vector<std::uint8_t> pixels;
};
// SSE2 is part of the x64 baseline. Read only complete vectors and
// reduce the four alpha bytes without making assumptions about RGB.
inline bool has_transparency(const Image& image) noexcept{
    auto p=image.pixels.data();
    std::size_t n=image.pixels.size();
    const auto full=_mm_set1_epi8(-1);
    while(n>=64){
        auto a=_mm_loadu_si128(reinterpret_cast<const __m128i*>(p));
        for(unsigned i=16;i<64;i+=16)
            a=_mm_and_si128(a,_mm_loadu_si128(reinterpret_cast<const __m128i*>(p+i)));
        if((_mm_movemask_epi8(_mm_cmpeq_epi8(a,full))&0x8888)!=0x8888)return true;
        p+=64;n-=64;
    }
    for(std::size_t i=3;i<n;i+=4)if(p[i]!=255)return true;
    return false;
}
Image decode_bmp(std::span<const std::uint8_t> bytes);
}
