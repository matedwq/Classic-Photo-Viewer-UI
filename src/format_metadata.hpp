#pragma once
#include "image_properties.hpp"
namespace cpv {
// Metadata-only technical fields. No full-pixel decode, no file operations.
void inspect_format_metadata(ImageProperties& out,std::span<const std::uint8_t> bytes);
bool valid_icc_header(std::span<const std::uint8_t> bytes) noexcept;
}
