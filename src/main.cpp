#include <windows.h>
#include <shellapi.h>
#include <commdlg.h>
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>
#include <stdexcept>
#include "bmp.hpp"

namespace {
constexpr wchar_t app[] = L"Classic Photo Viewer UI";
constexpr int Open=101, Previous=102, Next=103, Fit=104, ZoomIn=105, ZoomOut=106, Rotate=107, RotateBack=108;
cpv::Image image;
std::wstring current;
double zoom=0;
std::vector<HWND> buttons;

void load(HWND hwnd,const std::wstring& path) {
    try {
        std::ifstream f(std::filesystem::path(path), std::ios::binary|std::ios::ate);
        if (!f) throw std::runtime_error("open");
        auto end=f.tellg();
        if(end<0 || end>std::streamoff(256ull*1024*1024)) throw std::runtime_error("size");
        std::vector<std::uint8_t> data(static_cast<std::size_t>(end));
        f.seekg(0);
        if(!f.read(reinterpret_cast<char*>(data.data()),static_cast<std::streamsize>(data.size()))) throw std::runtime_error("read");
        auto next=cpv::decode_bmp(data);
        image=std::move(next); current=path; zoom=0;
        auto title=std::filesystem::path(path).filename().wstring()+L" - "+app;
        SetWindowTextW(hwnd,title.c_str());
        InvalidateRect(hwnd,nullptr,TRUE);
    } catch(const std::exception&) {
        MessageBoxW(hwnd,L"Cannot open image. This preview supports uncompressed 24/32-bit BMP only (up to 256 MiB).",app,MB_OK|MB_ICONWARNING);
    }
}
void choose(HWND hwnd) {
    wchar_t path[32768]{};
    OPENFILENAMEW o{}; o.lStructSize=sizeof(o); o.hwndOwner=hwnd;
    o.lpstrFilter=L"Bitmap images (*.bmp)\0*.bmp\0All files\0*.*\0";
    o.lpstrFile=path; o.nMaxFile=32768; o.Flags=OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR;
    if(GetOpenFileNameW(&o)) load(hwnd,path);
}
void navigate(HWND hwnd,int delta) {
    if(current.empty()) return;
    try {
        auto path=std::filesystem::absolute(current);
        auto dir=path.parent_path();
        WIN32_FIND_DATAW fd{};
        HANDLE h=FindFirstFileW((dir/L"*.bmp").c_str(),&fd);
        if(h==INVALID_HANDLE_VALUE) return;
        struct Guard { HANDLE h; ~Guard(){FindClose(h);} } guard{h};
        std::vector<std::wstring> list;
        do { if(!(fd.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)) list.emplace_back(fd.cFileName); } while(FindNextFileW(h,&fd));
        if(list.empty()) return;
        auto less=[](const auto& a,const auto& b){return CompareStringOrdinal(a.c_str(),-1,b.c_str(),-1,TRUE)==CSTR_LESS_THAN;};
        std::sort(list.begin(),list.end(),less);
        auto name=path.filename().wstring();
        auto it=std::find_if(list.begin(),list.end(),[&](const auto& n){return CompareStringOrdinal(n.c_str(),-1,name.c_str(),-1,TRUE)==CSTR_EQUAL;});
        if(it==list.end()) return;
        auto index=static_cast<std::ptrdiff_t>(it-list.begin())+delta;
        if(index>=0 && index<static_cast<std::ptrdiff_t>(list.size())) load(hwnd,(dir/list[static_cast<std::size_t>(index)]).wstring());
    } catch(const std::exception&) { MessageBoxW(hwnd,L"Cannot enumerate folder.",app,MB_OK|MB_ICONWARNING); }
}
double fit(HWND hwnd) {
    RECT r{}; GetClientRect(hwnd,&r);
    if(!image.width) return 1;
    return std::max(0.00001,std::min({1.0,double(std::max(1L,r.right))/image.width,double(std::max(1L,r.bottom-54))/image.height}));
}
void scale(HWND hwnd,double factor) {
    if(!image.width) return;
    zoom=std::clamp((zoom>0?zoom:fit(hwnd))*factor,0.00001,16.0);
    InvalidateRect(hwnd,nullptr,TRUE);
}
void rotate(HWND hwnd,bool clockwise) {
    if(!image.width) return;
    try {
        cpv::Image out{image.height,image.width,std::vector<std::uint8_t>(image.pixels.size())};
        for(std::uint32_t y=0;y<image.height;++y) for(std::uint32_t x=0;x<image.width;++x) {
            auto nx=clockwise?image.height-1-y:y;
            auto ny=clockwise?x:image.width-1-x;
            auto from=(std::size_t(y)*image.width+x)*4;
            auto to=(std::size_t(ny)*out.width+nx)*4;
            std::copy_n(image.pixels.data()+from,4,out.pixels.data()+to);
        }
        image=std::move(out); zoom=0; InvalidateRect(hwnd,nullptr,TRUE);
    } catch(const std::exception&) { MessageBoxW(hwnd,L"Not enough memory to rotate.",app,MB_OK|MB_ICONWARNING); }
}
LRESULT CALLBACK proc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp) {
    switch(msg) {
    case WM_CREATE: {
        auto menu=CreateMenu(); auto file=CreatePopupMenu();
        AppendMenuW(file,MF_STRING,Open,L"&Open...\tCtrl+O");
        AppendMenuW(menu,MF_POPUP,reinterpret_cast<UINT_PTR>(file),L"&File"); SetMenu(hwnd,menu);
        const wchar_t* labels[]={L"-",L"+",L"Fit",L"<",L">",L"Rotate left",L"Rotate right"};
        const int ids[]={ZoomOut,ZoomIn,Fit,Previous,Next,RotateBack,Rotate};
        for(int i=0;i<7;++i) buttons.push_back(CreateWindowW(L"BUTTON",labels[i],WS_CHILD|WS_VISIBLE|BS_PUSHBUTTON,
          0,0,0,0,hwnd,reinterpret_cast<HMENU>(static_cast<INT_PTR>(ids[i])),GetModuleHandleW(nullptr),nullptr));
        DragAcceptFiles(hwnd,TRUE); return 0;
    }
    case WM_SIZE: {
        int widths[]={40,40,50,45,45,90,90};
        RECT r{}; GetClientRect(hwnd,&r); int x=std::max(0L,(r.right-424)/2);
        for(std::size_t i=0;i<buttons.size();++i){MoveWindow(buttons[i],x,std::max(0L,r.bottom-44),widths[i],32,TRUE);x+=widths[i]+4;}
        InvalidateRect(hwnd,nullptr,TRUE);return 0;
    }
    case WM_DROPFILES: {
        auto drop=reinterpret_cast<HDROP>(wp);
        UINT n=DragQueryFileW(drop,0,nullptr,0);
        std::wstring path(n+1,L'\0'); DragQueryFileW(drop,0,path.data(),n+1); DragFinish(drop);
        path.resize(n); if(n) load(hwnd,path); return 0;
    }
    case WM_MOUSEWHEEL: scale(hwnd,GET_WHEEL_DELTA_WPARAM(wp)>0?1.25:0.8);return 0;
    case WM_COMMAND:
        switch(LOWORD(wp)){
        case Open:choose(hwnd);break;
        case Previous:navigate(hwnd,-1);break;
        case Next:navigate(hwnd,1);break;
        case Fit:zoom=0;InvalidateRect(hwnd,nullptr,TRUE);break;
        case ZoomIn:scale(hwnd,1.25);break;
        case ZoomOut:scale(hwnd,0.8);break;
        case Rotate:rotate(hwnd,true);break;
        case RotateBack:rotate(hwnd,false);break;
        default:return DefWindowProcW(hwnd,msg,wp,lp);
        } SetFocus(hwnd);return 0;
    case WM_PAINT: {
        PAINTSTRUCT ps{}; HDC dc=BeginPaint(hwnd,&ps);
        RECT r{}; GetClientRect(hwnd,&r); RECT view=r;view.bottom=std::max(0L,r.bottom-54);
        HBRUSH bg=CreateSolidBrush(RGB(238,243,249));FillRect(dc,&view,bg);DeleteObject(bg);
        RECT toolbar=r;toolbar.top=view.bottom;FillRect(dc,&toolbar,GetSysColorBrush(COLOR_BTNFACE));
        if(image.width && view.bottom>0) {
            double z=zoom>0?zoom:fit(hwnd);
            int w=std::max(1,int(std::min(100000000.0,image.width*z))), h=std::max(1,int(std::min(100000000.0,image.height*z)));
            BITMAPINFO bi{};bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);bi.bmiHeader.biWidth=static_cast<LONG>(image.width);
            bi.bmiHeader.biHeight=-static_cast<LONG>(image.height);bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;bi.bmiHeader.biCompression=BI_RGB;
            int saved=SaveDC(dc);IntersectClipRect(dc,0,0,view.right,view.bottom);
            SetStretchBltMode(dc,HALFTONE);SetBrushOrgEx(dc,0,0,nullptr);
            StretchDIBits(dc,(view.right-w)/2,(view.bottom-h)/2,w,h,0,0,image.width,image.height,image.pixels.data(),&bi,DIB_RGB_COLORS,SRCCOPY);
            if(saved) RestoreDC(dc,saved);
        } else { SetBkMode(dc,TRANSPARENT); DrawTextW(dc,L"Open or drop a BMP image",-1,&view,DT_CENTER|DT_VCENTER|DT_SINGLELINE); }
        EndPaint(hwnd,&ps);return 0;
    }
    case WM_DESTROY:PostQuitMessage(0);return 0;
    default:return DefWindowProcW(hwnd,msg,wp,lp);
    }
}
}
int WINAPI wWinMain(HINSTANCE inst,HINSTANCE,PWSTR,int show) {
    SetProcessDPIAware();
    WNDCLASSW wc{};wc.lpfnWndProc=proc;wc.hInstance=inst;wc.lpszClassName=L"CPVNativeWindow";wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);
    wc.hIcon=LoadIconW(nullptr,IDI_APPLICATION);wc.hbrBackground=GetSysColorBrush(COLOR_WINDOW);
    if(!RegisterClassW(&wc)) return 1;
    HWND hwnd=CreateWindowW(wc.lpszClassName,app,WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN,CW_USEDEFAULT,CW_USEDEFAULT,900,650,nullptr,nullptr,inst,nullptr);
    if(!hwnd) return 2;
    ShowWindow(hwnd,show);
    int count=0; auto args=CommandLineToArgvW(GetCommandLineW(),&count);
    if(args){if(count>1) load(hwnd,args[1]);LocalFree(args);}
    ACCEL keys[]={{FVIRTKEY|FCONTROL,'O',Open},{FVIRTKEY,VK_LEFT,Previous},{FVIRTKEY,VK_RIGHT,Next},{FVIRTKEY,VK_ADD,ZoomIn},{FVIRTKEY,VK_SUBTRACT,ZoomOut},{FVIRTKEY,'0',Fit}};
    HACCEL acc=CreateAcceleratorTableW(keys,6);
    MSG msg{};int result;
    while((result=GetMessageW(&msg,nullptr,0,0))>0) {
        if(!TranslateAcceleratorW(hwnd,acc,&msg)){TranslateMessage(&msg);DispatchMessageW(&msg);}
    }
    if(acc) DestroyAcceleratorTable(acc);
    return result<0?3:static_cast<int>(msg.wParam);
}
