#pragma once
#include "bmp.hpp"
namespace cpv {
// Initial baseline sequential Huffman decoder (SOF0, 8-bit, one scan).
// Returns top-down opaque BGRA; unsupported or malformed input throws.
Image decode_jpeg(std::span<const std::uint8_t> bytes);
}
