#pragma once
#include "bmp.hpp"
namespace cpv {
// Native 8-bit Huffman JPEG: SOF0/SOF1 (8-bit samples) sequential single/multiple scans and SOF2 progressive scans.
// Grayscale, RGB/YCbCr, Adobe CMYK/YCCK and named non-Adobe CMYK.
// Returns top-down opaque BGRA; unsupported or malformed input throws.
Image decode_jpeg(std::span<const std::uint8_t> bytes);
// Standalone viewing and shell thumbnails may show intact rows or a
// progressive image with a complete DC pass. Reduction uses the same
// denominators as decode_jpeg_reduced. Embedded streams remain strict.
struct JpegDisplay { Image image; bool partial{}; };
JpegDisplay decode_jpeg_for_display(std::span<const std::uint8_t> bytes,unsigned denominator=1);
// The same entropy/parser and color path with an averaged reduced IDCT.
// denominator is exactly 1, 2, 4 or 8; dimensions round up. All encoded
// coefficients/scans are still validated. Progressive coefficient storage
// retains the ordinary shared 256 MiB budget. Scale 1 is decode_jpeg exactly.
Image decode_jpeg_reduced(std::span<const std::uint8_t> bytes,unsigned denominator);
// TIFF baseline segment: explicit container color/sampling and independent global tables.
Image decode_jpeg_tiff(std::span<const std::uint8_t> bytes,std::span<const std::uint8_t> tables,
                       unsigned width,unsigned height,unsigned photo,unsigned hsub,unsigned vsub);
}
