#pragma once
#include "build_architecture.hpp"
#include "decode_policy.hpp"
#include <array>
#include <cstdint>
#include <cstring>
#include <vector>
#include <span>
#ifdef CPV_ARM64
#include "arch/arm64/neon.hpp"
#elif defined(CPV_AMD64)
#include <emmintrin.h>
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
#ifdef CPV_ARM64
        if(!decode_policy.scalar){
            std::uint64_t word;
            std::memcpy(&word,src,sizeof(word));
            if(word==std::uint64_t(src[0])*0x0101010101010101ULL){
                std::uint32_t colour;
                std::memcpy(&colour,&p[src[0]],4);
                auto flat=vreinterpretq_u8_u32(vdupq_n_u32(colour));
                // Long flat regions are common in indexed animations. Reuse
                // the lookup for another 16 indices only after checking all.
#ifdef __APPLE__
                // Test 64 consecutive indices with one horizontal reduction.
                // Keep short runs serial to avoid scheduling a worker per row.
                const auto target=vdupq_n_u8(src[0]);
                while(n>=72){
                    auto a=veorq_u8(vld1q_u8(src+8),target);
                    auto b=veorq_u8(vld1q_u8(src+24),target);
                    auto c=veorq_u8(vld1q_u8(src+40),target);
                    auto d=veorq_u8(vld1q_u8(src+56),target);
                    if(vmaxvq_u8(vorrq_u8(vorrq_u8(a,b),vorrq_u8(c,d))))break;
                    for(unsigned k=0;k<256;k+=16)vst1q_u8(dst+k,flat);
                    n-=64;src+=64;dst+=256;
                }
#endif
                while(n>=24){
                    const auto same=vceqq_u8(vld1q_u8(src+8),vdupq_n_u8(src[0]));
                    if(vminvq_u8(same)!=255)break;
                    vst1q_u8(dst,flat);vst1q_u8(dst+16,flat);
                    vst1q_u8(dst+32,flat);vst1q_u8(dst+48,flat);
                    n-=16;src+=16;dst+=64;
                }
                vst1q_u8(dst,flat);
                vst1q_u8(dst+16,flat);
                continue;
            }
        }
#endif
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

#if defined(__APPLE__) && defined(CPV_ARM64)
// Append a verified, display-order surface in a single pass. An unshared
// new destination needs no full clear before every byte is overwritten.
inline bool append_rows(std::span<const std::uint8_t> indices,std::vector<std::uint8_t>& pixels,
                        std::size_t w,std::span<const Colour> colors){
    if(w<128||w>4096||indices.size()<65536||indices.size()%w||
       decode_policy.scalar||!pixels.empty())return false;
    std::array<std::uint8_t,4*4096> line;
    pixels.reserve(indices.size()*4);
    for(std::size_t pos=0;pos<indices.size();pos+=w){
        auto* src=indices.data()+pos;
        if(!pos||std::memcmp(src-w,src,w))
            expand(src,line.data(),w,colors);
        pixels.insert(pixels.end(),line.data(),line.data()+4*w);
    }
    return true;
}
#endif

// Repeated index rows have the same expansion under this frame's
// palette. Compare the complete row before sharing its colour lookups.
inline void expand_rows(const std::uint8_t* src,std::uint8_t* dst,std::size_t n,
                        std::size_t width,std::span<const Colour> palette) noexcept{
    if(width<128||width>32768||n<width*4||decode_policy.scalar){
        expand(src,dst,n,palette);return;
    }
    expand(src,dst,width,palette);
    std::size_t i=width;
    for(;i+width<=n;i+=width){
        auto* row=dst+4*i;
        if(!std::memcmp(src+i,src+i-width,width))std::memcpy(row,row-4*width,4*width);
        else expand(src+i,row,width,palette);
    }
    if(i<n)expand(src+i,dst+4*i,n-i,palette);
}

inline bool opaque(std::span<const std::uint8_t> pixels) noexcept{
    // Four pixels per test. Pixels are straight BGRA and all targets are
    // little-endian. A non-opaque result still needs full alpha validation.
    auto n=pixels.size();
    auto* p=pixels.data();
#ifdef CPV_ARM64
    if(!decode_policy.scalar&&n>=64){
        auto all=vdupq_n_u8(255);
#ifdef __APPLE__
        // Four independent chains keep the latency of the alpha test
        // off the load path, with one exact reduction per group.
        if(n>=1024){
            auto b=all,c=all,d=all;
            for(;n>=256;n-=256,p+=256){
                for(unsigned i=0;i<256;i+=64){
                    auto v=vld1q_u8_x4(p+i);
                    all=vandq_u8(all,v.val[0]);
                    b=vandq_u8(b,v.val[1]);
                    c=vandq_u8(c,v.val[2]);
                    d=vandq_u8(d,v.val[3]);
                }
                if((n&8191)<256&&vminvq_u32(vreinterpretq_u32_u8(
                    vandq_u8(vandq_u8(all,b),vandq_u8(c,d))))<0xff000000u)return false;
            }
            all=vandq_u8(vandq_u8(all,b),vandq_u8(c,d));
        }
#endif
        for(;n>=64;n-=64,p+=64){
            // Stop scanning transparent animations before allocating the
            // presentation copy. Check small groups to keep opaque scans fast.
            if((n&4095)<64&&vminvq_u32(vreinterpretq_u32_u8(all))<0xff000000u)return false;
            auto lo=vandq_u8(vld1q_u8(p),vld1q_u8(p+16));
            auto hi=vandq_u8(vld1q_u8(p+32),vld1q_u8(p+48));
            all=vandq_u8(all,vandq_u8(lo,hi));
        }
        const auto alpha=vshrq_n_u32(vreinterpretq_u32_u8(all),24);
        if(vminvq_u32(alpha)!=255)return false;
    }
#elif defined(CPV_AMD64)
    // SSE2 is part of the AMD64 ABI. Check sixteen alpha bytes together.
    // Comparing to 0xff keeps non-binary alpha on the validation path.
    if(!decode_policy.scalar){
        const auto full=_mm_set1_epi8(-1);
        for(;n>=64;n-=64,p+=64){
            auto load=[p](int i){return _mm_loadu_si128(reinterpret_cast<const __m128i*>(p+i));};
            const auto a=_mm_and_si128(load(0),load(16));
            const auto b=_mm_and_si128(load(32),load(48));
            const auto ok=_mm_cmpeq_epi8(_mm_and_si128(a,b),full);
            if((_mm_movemask_epi8(ok)&0x8888)!=0x8888)return false;
        }
    }
#endif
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
