#pragma once
#include <windows.h>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <cstring>
#include <vector>
namespace cpv::test_capture {
using Check = void(*)(bool,const char*);
struct Shot {
    int width{},height{};std::vector<std::uint8_t> pixels;
};
inline void print_native(HWND window,HDC dc,const RECT& root,Check assert_capture,unsigned depth=0){
    assert_capture(depth<16,"bounded native capture child hierarchy");
    RECT outer{},client{};POINT origin{};
    assert_capture(GetWindowRect(window,&outer)&&GetClientRect(window,&client)&&ClientToScreen(window,&origin),"native print window and client coordinates");
    const int saved=SaveDC(dc);assert_capture(saved!=0,"save native print device context");
    SetViewportOrgEx(dc,outer.left-root.left,outer.top-root.top,nullptr);
    IntersectClipRect(dc,0,0,outer.right-outer.left,outer.bottom-outer.top);
    // Ask the actual window procedure for its nonclient frame. Unlike
    // PrintWindow, these synchronous messages do not require a desktop
    // compositor surface, which is absent on the Windows service runner.
    const int frame=SaveDC(dc);assert_capture(frame!=0,"save native frame device context");
    SendMessageW(window,WM_PRINT,reinterpret_cast<WPARAM>(dc),PRF_NONCLIENT);
    assert_capture(RestoreDC(dc,frame)!=FALSE,"restore native frame device context");
    SetViewportOrgEx(dc,origin.x-root.left,origin.y-root.top,nullptr);
    IntersectClipRect(dc,0,0,client.right,client.bottom);
    SendMessageW(window,WM_ERASEBKGND,reinterpret_cast<WPARAM>(dc),0);
    SendMessageW(window,WM_PRINTCLIENT,reinterpret_cast<WPARAM>(dc),PRF_CLIENT|PRF_ERASEBKGND);
    assert_capture(RestoreDC(dc,saved)!=FALSE,"restore native print device context");
    // Native Edit/Button/Static procedures also issue the real parent
    // WM_CTLCOLOR/WM_DRAWITEM callbacks. No control is drawn by this probe.
    const auto first=GetWindow(window,GW_CHILD);
    for(auto child=first?GetWindow(first,GW_HWNDLAST):nullptr;child;child=GetWindow(child,GW_HWNDPREV))
        // IsWindowVisible also tests hidden desktop/ancestor windows. Offscreen
        // rendering must respect this real control's own ShowWindow state.
        if((GetWindowLongPtrW(child,GWL_STYLE)&WS_VISIBLE)!=0)print_native(child,dc,root,assert_capture,depth+1);
}
inline Shot capture(HWND window,const std::filesystem::path& path,Check assert_capture){
    RedrawWindow(window,nullptr,nullptr,RDW_INVALIDATE|RDW_UPDATENOW|RDW_ALLCHILDREN);
    RECT bounds{};assert_capture(GetWindowRect(window,&bounds)!=FALSE,"capture native dialog bounds");Shot result;result.width=static_cast<int>(bounds.right-bounds.left);result.height=static_cast<int>(bounds.bottom-bounds.top);
    assert_capture(result.width>100&&result.width<3000&&result.height>100&&result.height<3000,"bounded native dialog dimensions");
    const auto dc=CreateCompatibleDC(nullptr);BITMAPINFO info{};info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);info.bmiHeader.biWidth=result.width;info.bmiHeader.biHeight=result.height;info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;info.bmiHeader.biCompression=BI_RGB;
    void* pixels=nullptr;const auto bitmap=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&pixels,nullptr,0);assert_capture(dc&&bitmap&&pixels,"native capture DIB allocation");const auto old=SelectObject(dc,bitmap);assert_capture(old&&old!=HGDI_ERROR,"select native capture DIB");
    std::memset(pixels,0,static_cast<std::size_t>(result.width)*result.height*4);
    print_native(window,dc,bounds,assert_capture);
    // CreateDIBSection requires synchronization before reading its shared
    // memory directly; native window procedures can batch GDI drawing.
    const bool flushed=GdiFlush()!=FALSE;
    result.pixels.resize(static_cast<std::size_t>(result.width)*result.height*4);std::memcpy(result.pixels.data(),pixels,result.pixels.size());SelectObject(dc,old);DeleteObject(bitmap);DeleteDC(dc);
    for(std::size_t i=3;i<result.pixels.size();i+=4)result.pixels[i]=255;
    BITMAPFILEHEADER header{};header.bfType=0x4d42;header.bfOffBits=sizeof(header)+sizeof(BITMAPINFOHEADER);header.bfSize=header.bfOffBits+static_cast<DWORD>(result.pixels.size());
    std::ofstream output(path,std::ios::binary);output.write(reinterpret_cast<const char*>(&header),sizeof(header));output.write(reinterpret_cast<const char*>(&info.bmiHeader),sizeof(info.bmiHeader));output.write(reinterpret_cast<const char*>(result.pixels.data()),static_cast<std::streamsize>(result.pixels.size()));assert_capture(static_cast<bool>(output),"save real native dialog capture");
    assert_capture(flushed,"GDI completed native dialog capture before DIB read");
    bool rendered=false;for(std::size_t i=0;i<result.pixels.size();i+=4)rendered|=result.pixels[i]!=0||result.pixels[i+1]!=0||result.pixels[i+2]!=0;
    assert_capture(rendered,"native dialog capture contains rendered RGB pixels rather than a blank black DIB");return result;
}
}
