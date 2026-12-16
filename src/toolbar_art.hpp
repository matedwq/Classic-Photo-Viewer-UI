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
// Original normal-color panel pieces: left, right, repeat, separator, middle.
inline constexpr std::array<Sheet,5> panelStandard{{
    {8,4146,16,33},{9,4147,16,33},{10,4148,5,33},{11,4149,3,21},{12,4178,40,51}
}};
inline constexpr std::array<Sheet,5> panelLarge{{
    {69,4260,20,41},{72,4263,20,41},{75,4266,6,41},{78,4269,3,26},{81,4272,55,64}
}};
struct Rect{unsigned x,y,width,height;};
struct PanelLayout{
    unsigned width,height,center;
    std::array<Rect,7> buttons;
    std::array<unsigned,2> separators;
};
PanelLayout panel_layout(bool largeDpi);
void blend_at(Image& opaque,const Image& source,unsigned x,unsigned y);
Image panel_background(bool largeDpi,const std::array<const Image*,5>& pieces,
                       std::uint8_t blue,std::uint8_t green,std::uint8_t red);
Image frame(const Image& sheet,Sheet spec,State state);
Image composite(const Image& source,std::uint8_t blue,std::uint8_t green,std::uint8_t red);
}
