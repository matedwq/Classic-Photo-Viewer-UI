#pragma once
#include "bmp.hpp"
#include <array>

namespace cpv::app_icon {
// Full-color target sizes for the P9.4 resource generator.
inline constexpr std::array<int,50> sizes{
    16,18,20,22,24,26,27,28,30,32,33,35,36,39,40,42,43,44,45,48,51,52,54,
    56,59,60,64,66,68,72,76,78,80,84,88,90,96,102,104,108,112,114,120,128,136,144,152,160,192,256
};
inline constexpr int minimum=16,maximum=1024;

// Approved icon 3. Straight, top-down BGRA. The renderer is stateless.
// Build-time and test callers only. No renderer in the Windows application.
Image render(int size);
} // namespace cpv::app_icon
