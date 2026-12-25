#pragma once
#include "build_architecture.hpp"
#include "decode_policy.hpp"
#include <array>
#include <cstdint>
#include <cstring>
#include <span>
#ifdef CPV_ARM64
#include "arch/arm64/neon.hpp"
#endif

namespace cpv::gif_detail {
using Colour=std::array<std::uint8_t,4>;

// The caller has already checked every index. The lookup preserves hidden RGB.
inline void expand(const std::uint8_t* src,std::uint8_t* dst,std::size_t n,
                   std::span<const Colour> palette) noexcept{
    auto* p=palette.data();
#ifdef CPV_ARM64
    if(n>=64&&palette.size()<=16&&!decode_policy.scalar){
        // Four interleaved byte channels for 16 successive pixels. Zero-padding
        // the table permits short global and local palettes without overread.
        std::array<Colour,16> padded{};
        std::memcpy(padded.data(),p,palette.size_bytes());
        const auto table=vld4q_u8(reinterpret_cast<const std::uint8_t*>(padded.data()));
        while(n>=16){
            const auto index=vld1q_u8(src);
            uint8x16x4_t pixels;
            for(unsigned k=0;k<4;++k)pixels.val[k]=vqtbl1q_u8(table.val[k],index);
            vst4q_u8(dst,pixels);
            src+=16;dst+=64;n-=16;
        }
    }
#endif
    // Keep the colour loads independent for 256-entry palettes. Constant
    // offsets allow paired stores even on unaligned subrectangles.
    for(;n>=8;n-=8,src+=8,dst+=32){
        std::memcpy(dst,   &p[src[0]],4);
        std::memcpy(dst+4, &p[src[1]],4);
        std::memcpy(dst+8, &p[src[2]],4);
        std::memcpy(dst+12,&p[src[3]],4);
        std::memcpy(dst+16,&p[src[4]],4);
        std::memcpy(dst+20,&p[src[5]],4);
        std::memcpy(dst+24,&p[src[6]],4);
        std::memcpy(dst+28,&p[src[7]],4);
    }
    for(std::size_t i=0;i<n;++i)std::memcpy(dst+i*4,&p[src[i]],4);
}

inline bool opaque(std::span<const std::uint8_t> pixels) noexcept{
    // Four pixels per test. Pixels are straight BGRA and all targets are
    // little-endian. A non-opaque result still needs full alpha validation.
    auto n=pixels.size();
    auto* p=pixels.data();
    std::uint64_t mask=~std::uint64_t{};
    while(n>=16){
        std::uint64_t a,b;
        std::memcpy(&a,p,8);
        std::memcpy(&b,p+8,8);
        mask&=a&b;
        p+=16;n-=16;
    }
    constexpr std::uint64_t alpha=0xff000000ff000000ULL;
    if((mask&alpha)!=alpha)return false;
    for(std::size_t i=3;i<n;i+=4)if(p[i]!=255)return false;
    return true;
}
}
