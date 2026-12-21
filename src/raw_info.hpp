#pragma once
#include "bmp.hpp"

namespace cpv {
// Sensor geometry and an optional, borrowed in-camera JPEG.
struct RawInfo {
    unsigned width{},height{},depth{},channels{},compression{},orientation{};
    unsigned crop_width{},crop_height{},entries{};
    bool bayer{},reduced_dng{};
    std::span<const std::uint8_t> preview;
    unsigned preview_width{},preview_height{},preview_orientation{};
    std::uint64_t work_pixels{};
};
}
