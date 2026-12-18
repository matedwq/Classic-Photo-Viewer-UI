#pragma once
#include "extra_formats.hpp"
namespace cpv {
// Standalone static SVG. No scripts, external documents, fonts or system renderer.
ExtraImageInfo read_svg(std::span<const std::uint8_t>, Image *output, unsigned edge);
} // namespace cpv
