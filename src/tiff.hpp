#pragma once
#include "bmp.hpp"
namespace cpv {
// First IFD of classic TIFF, II/MM, uncompressed strips, chunky 8-bit
// grayscale (WhiteIsZero/BlackIsZero) or RGB, orientation 1.
// Unsupported layouts are explicitly rejected; no GUI dispatch yet.
Image decode_tiff(std::span<const std::uint8_t> bytes);
}
