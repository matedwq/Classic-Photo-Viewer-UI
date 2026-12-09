#pragma once
#include "bmp.hpp"
#include <array>
#include <cstddef>
namespace cpv::toolbar {
enum class Control:unsigned {zoom,actual,fit,previous,slide,next,rotate_left,rotate_right};
enum class State:unsigned {disabled,normal,hover,pressed};
struct Sheet {std::size_t index;unsigned id,width,height;};
// Verified against the Windows 10 19044 visual atlas. Width is per frame.
inline constexpr std::array<Sheet,8> standard{{
    {6,4019,37,25},{7,4124,27,25},{13,4179,27,25},{2,4006,51,25},
    {0,4000,44,48},{1,4003,51,25},{3,4009,25,25},{4,4012,25,25}
}};
inline constexpr std::array<Sheet,8> large{{
    {60,4239,46,31},{63,4245,33,31},{66,4248,33,31},{48,4227,64,31},
    {42,4221,51,60},{45,4224,64,31},{51,4230,31,31},{54,4233,31,31}
}};
Image frame(const Image& sheet,Sheet spec,State state);
Image composite(const Image& source,std::uint8_t blue,std::uint8_t green,std::uint8_t red);
}
