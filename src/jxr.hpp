#pragma once
#include "extra_formats.hpp"
namespace cpv {
ExtraImageInfo read_jxr(std::span<const std::uint8_t>, Image *, bool *preview = nullptr, unsigned edge = 0);
}
