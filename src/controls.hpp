#pragma once
#include "toolbar_art.hpp"
#include <span>

namespace cpv::controls {
inline constexpr std::array<int,21> profiles{
  96,106,120,130,144,154,168,178,192,216,240,264,288,312,336,360,384,408,432,456,480
};
enum class Symbol : unsigned { copy,done,complete,properties,checksums,photoLarge,checksumsLarge,spinner };
inline constexpr unsigned symbolCount=8;
inline constexpr unsigned side(Symbol id) {
    switch(id) {
    case Symbol::copy: return 12;
    case Symbol::done: return 12;
    case Symbol::properties: case Symbol::checksums: return 16;
    case Symbol::photoLarge: case Symbol::checksumsLarge:return 32;
    default:return 28;
    }
}
inline unsigned scaled(unsigned n,int dpi,int base=96) {
    return (n*unsigned(dpi)+base/2)/base;
}
inline toolbar::Rect region(const toolbar::PanelLayout& layout,unsigned pos,int w,int h) {
    const auto b=layout.buttons.at(pos);
    const auto x=scaled(b.x,w,layout.width),y=scaled(b.y,h,layout.height);
    return {x,y,scaled(b.x+b.width,w,layout.width)-x,scaled(b.y+b.height,h,layout.height)-y};
}
struct Panel {
    Image normal;
    std::array<std::array<Image,4>,8> controls;
    int sourceDpi=0;
    unsigned face=0;
    void prepare(int dpi,unsigned background);
    const Image& button(toolbar::Control id,toolbar::State state) const {
        return controls.at(unsigned(id)).at(unsigned(state));
    }
    std::size_t bytes() const;
};
Image symbol(Symbol id,int dpi);
Image preview(std::size_t index);
inline constexpr auto previewCount=profiles.size()*(2+symbolCount);
#ifndef _WIN32
void setTestResource(std::span<const std::uint8_t>);
#endif
void verify();
} // namespace cpv::controls
