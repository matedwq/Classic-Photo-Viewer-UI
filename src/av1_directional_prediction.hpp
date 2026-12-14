#pragma once
#include <cstdint>
#include <span>
namespace cpv {
// Actual angle in degrees: one of the eight AV1 base angles plus 3*delta,
// delta in [-3,3]. Prepared top/left edges have w+min(w,h)/h+min(w,h)
// samples respectively, already substituted and extended by the caller.
// This kernel is the unfiltered directional path; no edge upsampling yet.
void av1_predict_directional(unsigned depth,unsigned width,unsigned height,
                             unsigned angle,std::span<const std::uint16_t> top,
                             std::span<const std::uint16_t> left,std::uint16_t corner,
                             std::span<std::uint16_t> dst);
}
