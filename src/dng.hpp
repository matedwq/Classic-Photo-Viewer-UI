#pragma once
#include "bmp.hpp"

namespace cpv {
using DngBytes=std::span<const std::uint8_t>;
struct DngInfo {
    unsigned width{},height{},depth{},channels{},compression{},orientation{};
    unsigned crop_width{},crop_height{},entries{};
    bool bayer{};
    DngBytes preview;
    unsigned preview_width{},preview_height{},preview_orientation{};
    std::uint64_t work_pixels{};
};
bool has_dng_signature(DngBytes bytes) noexcept;
DngInfo dng_info(DngBytes bytes);
Image decode_dng(DngBytes bytes);
}
