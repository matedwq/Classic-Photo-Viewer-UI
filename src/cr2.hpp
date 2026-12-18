#pragma once
#include "raw.hpp"
#include "raw_info.hpp"

namespace cpv {
bool has_cr2_signature(std::span<const std::uint8_t> bytes) noexcept;
// End of the primary display JPEG, from the bounded first TIFF directory.
std::uint64_t cr2_preview_end(std::span<const std::uint8_t> header);
RawInfo cr2_info(std::span<const std::uint8_t> bytes);
Image decode_cr2(std::span<const std::uint8_t> bytes);
namespace raw {
Sensor unpack_cr2(std::span<const std::uint8_t> bytes);
}
}
