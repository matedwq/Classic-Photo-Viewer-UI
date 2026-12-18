#pragma once
#include "bmp.hpp"
namespace cpv {
// All legal static PNG color types/depths, including Adam7, straight BGRA8 output.
// 16-bit samples are rounded to 8-bit; transparency compared at source depth.
bool has_png_signature(std::span<const std::uint8_t> bytes) noexcept;
// A recovered static PNG contains only the continuous prefix of complete rows.
struct PngDisplay{Image image;bool partial;};
PngDisplay decode_png_for_display(std::span<const std::uint8_t> bytes);
// Large non-interlaced PNGs are reduced as complete rows arrive.
Image decode_png_reduced(std::span<const std::uint8_t> bytes,unsigned edge);
Image decode_png(std::span<const std::uint8_t> bytes);
}
