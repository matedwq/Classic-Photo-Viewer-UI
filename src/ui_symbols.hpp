#pragma once
#include <windows.h>
#include "controls.hpp"

namespace cpv::ui {
// Keep one decoded mask per symbol at its current DPI. Spinner frames
// share a mask, with the dot index stored in the red channel.
inline const Image& glyph(controls::Symbol id,int dpi) {
    struct Slot { int dpi=0; Image image; };
    static thread_local std::array<Slot,controls::symbolCount> slots;
    auto& slot=slots.at(unsigned(id));
    if(slot.dpi!=dpi) {
        slot.image=controls::symbol(id,dpi);
        slot.dpi=dpi;
    }
    return slot.image;
}
inline void drawSymbol(HDC dc,controls::Symbol id,int dpi,int left,int top,int n,
                       COLORREF back,COLORREF ink,unsigned frame=0) noexcept {
    if(n<1)return;
    try {
        const auto& im=glyph(id,dpi);
        static thread_local std::vector<unsigned char> data;
        data.resize(im.pixels.size());
        for(std::size_t i=0;i<data.size();i+=4) {
            const auto a=im.pixels[i+3];
            const unsigned tone=65+((im.pixels[i+2]+8-(frame%8))%8)*23;
            for(unsigned c=0;c<3;++c) {
                const int shift=(2-c)*8;
                const auto fg=id==controls::Symbol::spinner?tone:((ink>>shift)&255);
                data[i+c]=static_cast<unsigned char>((fg*a+((back>>shift)&255)*(255-a)+127)/255);
            }
            data[i+3]=255;
        }
        BITMAPINFO bi{};auto& h=bi.bmiHeader;
        h.biSize=sizeof(h);h.biWidth=LONG(im.width);h.biHeight=-LONG(im.height);
        h.biPlanes=1;h.biBitCount=32;h.biCompression=BI_RGB;
        int saved=SaveDC(dc);
        if(saved) { SetStretchBltMode(dc,HALFTONE);SetBrushOrgEx(dc,0,0,nullptr); }
        StretchDIBits(dc,left,top,n,n,0,0,im.width,im.height,data.data(),&bi,DIB_RGB_COLORS,SRCCOPY);
        if(saved)RestoreDC(dc,saved);
    } catch(...) { OutputDebugStringW(L"Cannot load embedded UI symbol.\n"); }
}
}
