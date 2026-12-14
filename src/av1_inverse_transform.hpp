#pragma once
#include <array>
#include <cstdint>
#include <span>
namespace cpv {
// First reconstruction kernel: 4x4 only. Input is dequantized row-major
// coefficients; output is signed residual in final spatial orientation.
// Type numbering follows AV1; lossless selects WHT with type 0.
// Invalid size/type/depth/extent/range throws, no silent fallback.
std::array<std::int32_t,16> av1_inverse_transform4(
    unsigned depth,unsigned tx_size,unsigned tx_type,bool lossless,
    std::span<const std::int32_t> coefficients);
// 8x8 (1), 4x8 (5), 8x4 (6), all 16 lossy types. Exact row-major
// extents for input/output. No allocation; lossless remains 4x4 only.
void av1_inverse_transform8(unsigned depth,unsigned tx_size,unsigned tx_type,
                            std::span<const std::int32_t> coefficients,
                            std::span<std::int32_t> residual);
// 16x16 (2), 8x16 (7), 16x8 (8), 4x16 (13), 16x4 (14).
// 16x16 permits types 0..11; rectangles permit all 16 types.
void av1_inverse_transform16(unsigned depth,unsigned tx_size,unsigned tx_type,
                             std::span<const std::int32_t> coefficients,
                             std::span<std::int32_t> residual);
}
