#pragma once
#include <windows.h>
#include <uxtheme.h>
#include <algorithm>
#pragma comment(lib,"uxtheme.lib")

namespace cpv::ui {
// The older SDK target remains usable on systems without per-monitor v2.
inline constexpr UINT dpi_changed=0x02e0, refresh=WM_APP+471;
inline constexpr int rule_id=2210;
inline void enable_dpi(){
    using SetContext=BOOL(WINAPI*)(HANDLE);
    const auto set=reinterpret_cast<SetContext>(GetProcAddress(GetModuleHandleW(L"user32.dll"),"SetProcessDpiAwarenessContext"));
    if(!set||!set(reinterpret_cast<HANDLE>(static_cast<INT_PTR>(-4))))SetProcessDPIAware();
}
inline int dpi_for(HWND window){
    using GetDpi=UINT(WINAPI*)(HWND);
    static const auto get=reinterpret_cast<GetDpi>(GetProcAddress(GetModuleHandleW(L"user32.dll"),"GetDpiForWindow"));
    if(get)if(auto value=get(window))return static_cast<int>(value);
    auto dc=GetDC(window);if(!dc)return 96;
    const int value=GetDeviceCaps(dc,LOGPIXELSX);ReleaseDC(window,dc);
    return value>0?value:96;
}
inline BOOL frame(RECT* r,DWORD style,BOOL menu,DWORD extended,int dpi){
    using Adjust=BOOL(WINAPI*)(LPRECT,DWORD,BOOL,DWORD,UINT);
    static const auto adjust=reinterpret_cast<Adjust>(GetProcAddress(GetModuleHandleW(L"user32.dll"),"AdjustWindowRectExForDpi"));
    return adjust?adjust(r,style,menu,extended,dpi):AdjustWindowRectEx(r,style,menu,extended);
}
struct Icons {
    HICON smallIcon{},largeIcon{};
    int smallPixels{},largePixels{};
    HWND owner{};
    Icons()=default;
    Icons(const Icons&)=delete;
    Icons& operator=(const Icons&)=delete;
    ~Icons(){if(smallIcon)DestroyIcon(smallIcon);if(largeIcon)DestroyIcon(largeIcon);}
    bool apply(HWND window,int dpi) {
        if(!window || dpi<=0)return false;
        const int smallSize=MulDiv(16,dpi,96),largeSize=MulDiv(32,dpi,96);
        if(smallSize<=0 || largeSize<=0)return false;
        // Group 101 contains the 50 prebuilt sizes. Let USER32 scale an
        // existing frame for any other DPI. Never rasterize in the viewer.
        auto load=[](int n) {
            return static_cast<HICON>(LoadImageW(GetModuleHandleW(nullptr),
                MAKEINTRESOURCEW(101),IMAGE_ICON,n,n,LR_DEFAULTCOLOR));
        };
        auto nextSmall=smallPixels==smallSize?smallIcon:load(smallSize);
        if(!nextSmall)return false;
        auto nextLarge=largePixels==largeSize?largeIcon:load(largeSize);
        if(!nextLarge) {
            if(nextSmall!=smallIcon)DestroyIcon(nextSmall);
            return false;
        }
        // Both replacements exist before retiring any owned handle. An
        // unchanged size keeps the handle across layout and page changes.
        auto set=[&](int kind,HICON& owned,HICON next) {
            if(owner!=window || owned!=next)
                SendMessageW(window,WM_SETICON,kind,reinterpret_cast<LPARAM>(next));
            if(owned && owned!=next)DestroyIcon(owned);
            owned=next;
        };
        set(ICON_SMALL,smallIcon,nextSmall);
        set(ICON_BIG,largeIcon,nextLarge);
        smallPixels=smallSize;largePixels=largeSize;owner=window;
        return true;
    }
};

// Coordinates are in 96-DPI client pixels. Always rebuild from this grid
// after Windows has finished its automatic per-monitor dialog processing.
struct Layout {
    static constexpr int width=476,height=260,bw=124,bh=25,margin=10,right=342,footer=225;
    int dpi=96;
    HFONT normal{},bold{};
    Icons icons;
    ~Layout(){if(normal)DeleteObject(normal);if(bold)DeleteObject(bold);}
    int px(int n)const{return MulDiv(n,dpi,96);}
    void place(HWND w,int id,int x,int y,int cx,int cy)const{
        SetWindowPos(GetDlgItem(w,id),nullptr,px(x),px(y),px(cx),px(cy),SWP_NOZORDER|SWP_NOACTIVATE);
    }
    void button(HWND w,int id,int x,int y=footer)const{place(w,id,x,y,bw,bh);}
    bool apply(HWND w,int heading,int divider,int target=0){
        dpi=target?target:dpi_for(w);
        LOGFONTW lf{};lf.lfHeight=-MulDiv(9,dpi,72);lf.lfWeight=FW_NORMAL;
        lf.lfCharSet=DEFAULT_CHARSET;lf.lfQuality=CLEARTYPE_QUALITY;
        lstrcpyW(lf.lfFaceName,L"Segoe UI");
        auto plain=CreateFontIndirectW(&lf);lf.lfWeight=FW_BOLD;
        auto heavy=CreateFontIndirectW(&lf);
        if(!plain||!heavy){if(plain)DeleteObject(plain);if(heavy)DeleteObject(heavy);return false;}
        for(HWND child=GetWindow(w,GW_CHILD);child;child=GetWindow(child,GW_HWNDNEXT)){
            wchar_t cls[32]{};GetClassNameW(child,cls,32);
            if(!normal&&lstrcmpiW(cls,L"Button")==0)SetWindowTheme(child,L"",L"");
            SendMessageW(child,WM_SETFONT,reinterpret_cast<WPARAM>(GetDlgCtrlID(child)==heading?heavy:plain),FALSE);
        }
        if(normal)DeleteObject(normal);if(bold)DeleteObject(bold);
        normal=plain;bold=heavy;
        icons.apply(w,dpi);
        RECT b{},client{};GetWindowRect(w,&b);GetClientRect(w,&client);
        const int cx=px(width)+b.right-b.left-client.right,cy=px(height)+b.bottom-b.top-client.bottom;
        int x=b.left+(b.right-b.left-cx)/2,y=b.top+(b.bottom-b.top-cy)/2;
        MONITORINFO m{sizeof(m)};
        if(GetMonitorInfoW(MonitorFromWindow(w,MONITOR_DEFAULTTONEAREST),&m)){
            const RECT area=m.rcWork;
            x=std::clamp<int>(x,area.left,std::max(area.left,area.right-cx));
            y=std::clamp<int>(y,area.top,std::max(area.top,area.bottom-cy));
        }
        SetWindowPos(w,nullptr,x,y,cx,cy,SWP_NOZORDER|SWP_NOACTIVATE);
        place(w,heading,14,10,354,19);
        place(w,rule_id,margin,divider,width-margin*2,1);
        InvalidateRect(w,nullptr,TRUE);
        return true;
    }
};
inline bool divider(const DRAWITEMSTRUCT& d){
    if(d.CtlID!=rule_id)return false;
    HIGHCONTRASTW hc{sizeof(hc)};
    const bool contrast=SystemParametersInfoW(SPI_GETHIGHCONTRAST,sizeof(hc),&hc,0)&&(hc.dwFlags&HCF_HIGHCONTRASTON);
    SetDCBrushColor(d.hDC,contrast?GetSysColor(COLOR_BTNTEXT):RGB(208,208,208));
    FillRect(d.hDC,&d.rcItem,static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));return true;
}
inline void draw_copy(const DRAWITEMSTRUCT& d,int dpi){
    auto dc=d.hDC;auto r=d.rcItem;
    auto fill=[&](COLORREF color){SetDCBrushColor(dc,color);FillRect(dc,&r,static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));};
    const auto back=(d.itemState&ODS_SELECTED)?RGB(216,216,216):RGB(235,235,235);
    fill(RGB(162,162,162));InflateRect(&r,-1,-1);fill(back);
    const auto saved=SaveDC(dc);if(!saved)return;
    SetDCPenColor(dc,RGB(77,77,77));SelectObject(dc,GetStockObject(DC_PEN));SelectObject(dc,GetStockObject(DC_BRUSH));
    const int n=MulDiv(8,dpi,96),off=MulDiv(3,dpi,96);
    const int x=(r.left+r.right-n-off)/2,y=(r.top+r.bottom-n-off)/2;
    RoundRect(dc,x+off,y,x+off+n,y+n,off,off);RoundRect(dc,x,y+off,x+n,y+off+n,off,off);
    if(d.itemState&ODS_FOCUS)DrawFocusRect(dc,&r);
    RestoreDC(dc,saved);
}
}
