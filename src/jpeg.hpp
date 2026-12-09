#pragma once
#include "bmp.hpp"
namespace cpv {
// Native 8-bit Huffman JPEG: SOF0 sequential single/multiple scans and SOF2 progressive scans.
// Returns top-down opaque BGRA; unsupported or malformed input throws.
Image decode_jpeg(std::span<const std::uint8_t> bytes);
}
