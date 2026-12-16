#pragma once
#include "png.hpp"
#include <cstddef>
namespace cpv {
std::size_t embedded_graphics_count() noexcept;
std::span<const std::uint8_t> embedded_graphics_bytes(std::size_t index);
Image embedded_graphics_image(std::size_t index);
}
