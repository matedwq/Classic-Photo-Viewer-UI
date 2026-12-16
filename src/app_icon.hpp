#pragma once
#include "bmp.hpp"
#include <array>

namespace cpv::app_icon {
// Full-color target sizes for the P9.4 resource generator.
inline constexpr std::array<int,19> sizes{
    16,20,24,28,32,36,40,48,56,64,72,80,96,112,128,144,160,192,256
};
inline constexpr int minimum=16,maximum=1024;

// Approved icon 3. Straight, top-down BGRA. The renderer is stateless.
// Called for asset generation or a new target size, never from WM_PAINT.
Image render(int size);
} // namespace cpv::app_icon
