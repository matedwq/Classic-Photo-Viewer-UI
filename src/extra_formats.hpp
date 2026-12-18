#pragma once
#include "bmp.hpp"
#include <string_view>
namespace cpv {
struct ExtraImageInfo {
    std::string_view format;
    unsigned width{}, height{};
};
// Signature and bounded header inspection. No raster allocation.
ExtraImageInfo extra_info(std::span<const std::uint8_t>);
Image decode_extra(std::span<const std::uint8_t>, unsigned edge = 0);
} // namespace cpv
