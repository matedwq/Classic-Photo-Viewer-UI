#pragma once
#include "bmp.hpp"
namespace cpv {
// First IFD of classic TIFF, II/MM, uncompressed strips, chunky
// grayscale 1/2/4/8/16-bit, indexed 1/2/4/8-bit, RGB 8/16-bit,
// orientation 1. Unsigned samples, opaque BGRA8.
// Unsupported layouts are explicitly rejected; no GUI dispatch yet.
Image decode_tiff(std::span<const std::uint8_t> bytes);
}
