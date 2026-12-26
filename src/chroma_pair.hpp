#pragma once
#include "build_architecture.hpp"
#include "decode_policy.hpp"
#include <cstdint>
#if defined(CPV_ARM64)
#include "arch/arm64/neon.hpp"
#elif !defined(CPV_ICON_HOST)
#include <emmintrin.h>
#endif

namespace cpv::chroma {
// One 2:1 centred row, starting at an even luma position. Vertical and
// horizontal taps share a single rounding operation. Equal rows give 4:2:2.
// Neither SIMD path reads a padded sample or writes beyond an odd right edge.
inline void expand(const std::uint8_t* a,const std::uint8_t* b,unsigned width,
                   unsigned first,unsigned count,std::uint8_t* out) noexcept{
    unsigned k=first/2,j=0;
    auto value=[&](unsigned x){return 3u*a[x]+b[x];};
    auto pair=[&]{
        const auto v=3*value(k);
        out[j++]=std::uint8_t((v+value(k?k-1:k)+8)>>4);
        if(j<count)out[j++]=std::uint8_t((v+value(k+1<width?k+1:k)+8)>>4);
        ++k;
    };
    if(!k&&count)pair();
    if(!decode_policy.scalar){
#if defined(CPV_ARM64)
#include "arch/arm64/chroma_pair.inc"
#elif !defined(CPV_ICON_HOST)
#include "arch/amd64/chroma_pair.inc"
#endif
    }
    while(j<count)pair();
}
}
