#pragma once
#include "bmp.hpp"
namespace cpv {
bool has_gif_signature(std::span<const std::uint8_t> bytes) noexcept;
// Viewer only. Never pass an embedded JPEG off as a developed RAW image.
Image decode_for_viewer(std::span<const std::uint8_t> bytes,bool& camera_preview,bool* heif_base=nullptr,bool* incomplete=nullptr,bool* saved_composite=nullptr);
// Detect supported formats from bytes, not the filename extension.
Image decode_image(std::span<const std::uint8_t> bytes);
}
