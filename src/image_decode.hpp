#pragma once
#include "bmp.hpp"
namespace cpv {
// Detect supported formats from bytes, not the filename extension.
Image decode_image(std::span<const std::uint8_t> bytes);
}
