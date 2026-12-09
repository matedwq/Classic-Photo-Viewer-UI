#pragma once
#include "bmp.hpp"
namespace cpv {
// Initial scope: 8-bit noninterlaced RGB/RGBA, straight BGRA samples.
Image decode_png(std::span<const std::uint8_t> bytes);
}
