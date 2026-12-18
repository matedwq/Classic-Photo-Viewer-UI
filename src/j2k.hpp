#pragma once
#include "bmp.hpp"
#include <utility>

namespace cpv {
bool has_j2k_signature(std::span<const std::uint8_t> bytes) noexcept;
// JPEG 2000 Part 1, 8-bit grayscale, palette or RGB. A nonzero edge
// requests wavelet reduction, retaining at least the target resolution.
std::pair<unsigned,unsigned> j2k_size(std::span<const std::uint8_t> bytes);
Image decode_j2k(std::span<const std::uint8_t> bytes,unsigned edge=0);
}
