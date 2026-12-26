#pragma once
#include <algorithm>
#include <bit>
#include <cmath>

namespace cpv::color {
// IEEE binary16 with round-to-nearest, ties-to-even. Preserve signed
// highlights and subnormal components in extended linear RGB.
inline float halfValue(unsigned v) {
    auto exp = (v >> 10) & 31;
    if (exp == 31)
        return 0;
    if (exp == 0)
        return float(v & 1023) * (v & 32768 ? -0x1p-24f : 0x1p-24f);
    return std::bit_cast<float>(((v & 32768) << 16) | ((exp + 112) << 23) | ((v & 1023) << 13));
}
inline unsigned toHalf(float x) {
    auto raw = std::bit_cast<unsigned>(x);
    unsigned sign = (raw >> 16) & 32768;
    int e = int(raw >> 23 & 255) - 112;
    auto m = raw & 0x7fffff;
    if (e >= 31)
        return sign | 0x7bff;
    if (e < -10)
        return sign;
    if (e <= 0)
        m |= 1 << 23;
    unsigned shift = 13 + std::max(0, 1 - e);
    auto n = m >> shift, tail = m & ((1u << shift) - 1), mid = 1u << (shift - 1);
    return sign | ((unsigned(std::max(0, e)) << 10) + n + unsigned(tail > mid || (tail == mid && (n & 1))));
}

inline unsigned short scRGB(float value) {
    return static_cast<unsigned short>(toHalf(std::isfinite(value)?std::clamp(value,-125.f,125.f):0.f));
}
// Display capacity is measured in stops above the base rendition.
inline float gainWeight(float headroom,float minimum,float maximum) {
    if(!(headroom>0)||!std::isfinite(headroom))return 1;
    const auto stops=std::log2(std::max(1.f,headroom));
    return maximum>minimum?std::clamp((stops-minimum)/(maximum-minimum),0.f,1.f):
                           float(stops>=maximum);
}
}
