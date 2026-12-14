#pragma once
#include <cstdint>
#include <span>
#include <cstddef>
namespace cpv {
// Derive Q3 mean-centered chroma-resolution luma. Visible dimensions are
// in chroma samples, multiples of four; replicate the last valid row/column.
void av1_cfl_ac(unsigned depth,unsigned sx,unsigned sy,unsigned w,unsigned h,
    unsigned vw,unsigned vh,std::span<const std::uint16_t> luma,std::size_t stride,
    std::span<std::int16_t> ac);
// Empty top/left spans mean unavailable edges. Alpha is signed Q3.
void av1_predict_cfl(unsigned depth,unsigned w,unsigned h,int alpha,
    std::span<const std::int16_t> ac,std::span<const std::uint16_t> top,
    std::span<const std::uint16_t> left,std::span<std::uint16_t> dst);
}
