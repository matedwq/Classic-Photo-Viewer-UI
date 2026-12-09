#pragma once
#include <cstdint>
#include <span>
#include <vector>
namespace cpv {
struct Image {
    std::uint32_t width{}, height{};
    // Top-down BGRA, alpha always 255 for this initial BMP implementation.
    std::vector<std::uint8_t> pixels;
};
Image decode_bmp(std::span<const std::uint8_t> bytes);
}
