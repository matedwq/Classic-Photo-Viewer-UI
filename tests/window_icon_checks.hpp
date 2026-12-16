#pragma once
#include <windows.h>

namespace cpv::icon_test {
inline HICON get(HWND w,int kind) {
    return reinterpret_cast<HICON>(SendMessageW(w,WM_GETICON,kind,0));
}
inline bool dimensions(HICON h,int size) {
    ICONINFO ii{};
    if (!h || !GetIconInfo(h,&ii)) return false;
    BITMAP bm{};
    const bool ok=ii.fIcon && ii.hbmColor &&
        GetObjectW(ii.hbmColor,sizeof(bm),&bm)==sizeof(bm) &&
        bm.bmWidth==size && bm.bmHeight==size && bm.bmBitsPixel==32;
    if (ii.hbmColor) DeleteObject(ii.hbmColor);
    if (ii.hbmMask) DeleteObject(ii.hbmMask);
    return ok;
}
inline bool pair(HWND w,int dpi) {
    return dimensions(get(w,ICON_SMALL),MulDiv(16,dpi,96)) &&
           dimensions(get(w,ICON_BIG),MulDiv(32,dpi,96));
}
}
