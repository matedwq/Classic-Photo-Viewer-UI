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
}
