#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <commdlg.h>
#ifdef CPV_EMBEDDED_GRAPHICS
#include <commctrl.h>
#include <map>
#include "toolbar_art.hpp"
#endif
#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>
#include <stdexcept>
#include <cstddef>
#include <cstring>
#include "bmp.hpp"
#include "image_decode.hpp"
#include "apng_playback.hpp"
#include "gif_playback.hpp"
#include "webp_playback.hpp"
#include <variant>
#include "version.hpp"
#include "about_dialog.hpp"
#include <memory>
#include <utility>
#include "read_only_input.hpp"
#include "zoom_model.hpp"
#ifdef CPV_EMBEDDED_GRAPHICS
#include "embedded_graphics.hpp"
#endif

namespace {
constexpr wchar_t app[] = L"Classic Photo Viewer UI";
constexpr int Open=101, Previous=102, Next=103, Fit=104, ZoomIn=105, ZoomOut=106, Rotate=107, RotateBack=108, Slide=109, Full=110, Actual=111, CmdExitFullscreen=112, CmdZoomMenu=113, CmdToggleFit=114, About=115;
HACCEL createViewerAccelerators(){
    ACCEL keys[]={{FVIRTKEY|FCONTROL,'O',Open},{FVIRTKEY,VK_LEFT,Previous},{FVIRTKEY,VK_RIGHT,Next},{FVIRTKEY,VK_ADD,ZoomIn},{FVIRTKEY,VK_SUBTRACT,ZoomOut},{FVIRTKEY,'0',Fit},{FVIRTKEY,'1',Actual},{FVIRTKEY,VK_F5,Slide},{FVIRTKEY,VK_F11,Full},{FVIRTKEY,VK_ESCAPE,CmdExitFullscreen}};
    return CreateAcceleratorTableW(keys,static_cast<int>(sizeof(keys)/sizeof(keys[0])));
}
cpv::Image image;
bool imageHasAlpha=false;
std::vector<std::uint8_t> alphaDisplay;
bool alphaDisplayFull=false;
void resetAlphaDisplay() noexcept{std::vector<std::uint8_t>().swap(alphaDisplay);}
std::wstring current;
bool hasTransparency(const cpv::Image& im){
    for(std::size_t i=3;i<im.pixels.size();i+=4)if(im.pixels[i]!=255)return true;
    return false;
}
#ifdef CPV_EMBEDDED_GRAPHICS
bool graphicsPreview=false;
std::size_t graphicIndex=0;
#endif
double zoom=0;
std::vector<HWND> buttons;
bool full=false, slideshow=false, dragging=false;
LONG_PTR savedStyle{};
WINDOWPLACEMENT savedPlacement{sizeof(WINDOWPLACEMENT)};
HMENU savedMenu{};
bool savedVisible=false;
RECT savedBounds{};
const char* fullStage="not started";
DWORD fullError=0;
UINT_PTR slideTimer=0;
constexpr UINT slideIntervalMs=3000;
UINT_PTR nextSlideTimer=100; // shared monotonically increasing timer IDs
UINT_PTR animationTimer=0;
// All three native animation codecs expose the same playback operations. Keep a single
// timer/rotation lifecycle, without changing either codec's loop semantics.
class ViewerPlayback {
    std::variant<cpv::ApngPlayback,cpv::GifPlayback,cpv::WebpPlayback> model_;
public:
    explicit ViewerPlayback(cpv::Apng a):model_(std::in_place_type<cpv::ApngPlayback>,std::move(a)){}
    explicit ViewerPlayback(cpv::Gif g):model_(std::in_place_type<cpv::GifPlayback>,std::move(g)){}
    explicit ViewerPlayback(cpv::WebpAnimation a):model_(std::in_place_type<cpv::WebpPlayback>,std::move(a)){}
    const cpv::Image& image() const noexcept{return std::visit([](const auto& p)->const cpv::Image&{return p.image();},model_);}
    std::size_t index() const noexcept{return std::visit([](const auto& p){return p.index();},model_);}
    std::uint64_t completed_plays() const noexcept{return std::visit([](const auto& p){return p.completed_plays();},model_);}
    bool finished() const noexcept{return std::visit([](const auto& p){return p.finished();},model_);}
    std::uint32_t delay_ms() const noexcept{return std::visit([](const auto& p){return p.delay_ms();},model_);}
    bool advance(){return std::visit([](auto& p){return p.advance();},model_);}
};
std::unique_ptr<ViewerPlayback> animation;
unsigned animationTurns=0;
POINT pan{}, lastMouse{};
int dpi=96;
int wheelRemainder=0;
double fit(HWND hwnd);
void clampPan(HWND hwnd);
void invalidateView(HWND hwnd);
int px(int n){return MulDiv(n,dpi,96);}
#ifdef CPV_EMBEDDED_GRAPHICS
namespace art=cpv::toolbar;
HWND hotButton=nullptr, tooltipWindow=nullptr;
HWND zoomPopup=nullptr, zoomTrack=nullptr;
// Keep diagnostic data in memory; the production viewer writes no log files.
const char* creationStage="not started";
DWORD creationError=0;
unsigned creationIndex=0;
const char* tooltipStage="not started";
DWORD tooltipError=0;
unsigned tooltipIndex=0;
UINT tooltipInfoSize=0;
std::array<UINT,3> tooltipSizeAttempts{};
std::array<DWORD,3> tooltipAttemptErrors{};
std::array<unsigned,3> tooltipAttemptCounts{};
unsigned tooltipAttempts=0;
constexpr int originalIds[]={CmdZoomMenu,CmdToggleFit,Previous,Slide,Next,RotateBack,Rotate};
art::Control controlFor(int id){
    switch(id){
    case CmdZoomMenu:return art::Control::zoom;
    case CmdToggleFit:return zoom>0?art::Control::fit:art::Control::actual;
    case Previous:return art::Control::previous;
    case Slide:return art::Control::slide;
    case Next:return art::Control::next;
    case RotateBack:return art::Control::rotate_left;
    case Rotate:return art::Control::rotate_right;
    default:throw std::runtime_error("unknown original toolbar control");
    }
}
art::Sheet sheetFor(int id){return (dpi>=120?art::large:art::standard)[static_cast<unsigned>(controlFor(id))];}
int artPx(unsigned n){return std::max(1,MulDiv(static_cast<int>(n),dpi,dpi>=120?120:96));}
const cpv::Image& getSheet(art::Sheet spec){
    static std::map<std::size_t,cpv::Image> cache;
    auto i=cache.find(spec.index);
    if(i==cache.end())i=cache.emplace(spec.index,cpv::embedded_graphics_image(spec.index)).first;
    return i->second;
}
art::PanelLayout panelLayout(){return art::panel_layout(dpi>=120);}
RECT panelRect(HWND hwnd){
    RECT r{};GetClientRect(hwnd,&r);const auto l=panelLayout();
    int w=std::min<int>(r.right,artPx(l.width)),h=artPx(l.height);
    int x=(r.right-w)/2,y=std::max(0L,r.bottom-px(33)-h/2);
    return {x,y,x+w,y+h};
}
cpv::Image panelBackground(bool largeDpi,COLORREF bg){
    const auto& specs=largeDpi?art::panelLarge:art::panelStandard;
    std::array<const cpv::Image*,5> pieces{};
    for(unsigned i=0;i<5;++i)pieces[i]=&getSheet(specs[i]);
    return art::panel_background(largeDpi,pieces,GetBValue(bg),GetGValue(bg),GetRValue(bg));
}
void paintPanel(HDC dc,const cpv::Image& pixels,RECT target){
    if(target.right<=target.left||target.bottom<=target.top)return;
    BITMAPINFO bi{};bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);bi.bmiHeader.biWidth=static_cast<LONG>(pixels.width);
    bi.bmiHeader.biHeight=-static_cast<LONG>(pixels.height);bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;bi.bmiHeader.biCompression=BI_RGB;
    SetStretchBltMode(dc,HALFTONE);SetBrushOrgEx(dc,0,0,nullptr);
    StretchDIBits(dc,target.left,target.top,target.right-target.left,target.bottom-target.top,0,0,pixels.width,pixels.height,pixels.pixels.data(),&bi,DIB_RGB_COLORS,SRCCOPY);
}
const wchar_t* tooltipText(int id){
    switch(id){
    case CmdZoomMenu:return L"Zoom";
    case CmdToggleFit:return zoom>0?L"Fit to window":L"Actual size";
    case Previous:return L"Previous (Left arrow)";
    case Slide:return L"Play slide show (F5)";
    case Next:return L"Next (Right arrow)";
    case RotateBack:return L"Rotate counterclockwise";
    case Rotate:return L"Rotate clockwise";
    default:return L"";
    }
}
TOOLINFOW toolInfo(HWND owner,HWND button){
    TOOLINFOW t{};t.cbSize=tooltipInfoSize;t.uFlags=TTF_IDISHWND|TTF_SUBCLASS;t.hwnd=owner;
    t.uId=reinterpret_cast<UINT_PTR>(button);t.lpszText=const_cast<wchar_t*>(tooltipText(GetDlgCtrlID(button)));
    return t;
}
bool createTooltips(HWND hwnd){
    // Common controls 5.x/6.x support different TOOLINFO structure versions.
    // V2 excludes lpReserved; V1 excludes lParam as well.
    constexpr UINT sizes[]={static_cast<UINT>(offsetof(TOOLINFOW,lpReserved)),
                            static_cast<UINT>(offsetof(TOOLINFOW,lParam)),
                            static_cast<UINT>(sizeof(TOOLINFOW))};
    tooltipAttempts=0;
    for(auto size:sizes){
        const unsigned attempt=tooltipAttempts++;
        tooltipInfoSize=size;tooltipSizeAttempts[attempt]=size;
        tooltipStage="CreateWindowExW(TOOLTIPS_CLASSW)";tooltipIndex=0;
        SetLastError(0);
        tooltipWindow=CreateWindowExW(WS_EX_TOPMOST,TOOLTIPS_CLASSW,nullptr,WS_POPUP|TTS_ALWAYSTIP|TTS_NOPREFIX,
            CW_USEDEFAULT,CW_USEDEFAULT,CW_USEDEFAULT,CW_USEDEFAULT,hwnd,nullptr,GetModuleHandleW(nullptr),nullptr);
        if(!tooltipWindow){tooltipError=GetLastError();tooltipAttemptErrors[attempt]=tooltipError;continue;}
        SendMessageW(tooltipWindow,TTM_SETMAXTIPWIDTH,0,px(320));
        SendMessageW(tooltipWindow,TTM_SETDELAYTIME,TTDT_INITIAL,500);
        SendMessageW(tooltipWindow,TTM_SETDELAYTIME,TTDT_AUTOPOP,5000);
        tooltipStage="TTM_ADDTOOLW";
        bool ok=true;
        for(unsigned i=0;i<buttons.size();++i){
            tooltipIndex=i;
            auto t=toolInfo(hwnd,buttons[i]);SetLastError(0);
            if(!SendMessageW(tooltipWindow,TTM_ADDTOOLW,0,reinterpret_cast<LPARAM>(&t))){
                tooltipError=GetLastError();ok=false;break;
            }
            ++tooltipAttemptCounts[attempt];
        }
        if(ok&&SendMessageW(tooltipWindow,TTM_GETTOOLCOUNT,0,0)==static_cast<LRESULT>(buttons.size())){
            tooltipStage="PASS";tooltipError=0;return true;
        }
        if(ok){tooltipStage="TTM_GETTOOLCOUNT";tooltipError=0;}
        tooltipAttemptErrors[attempt]=tooltipError;
        DestroyWindow(tooltipWindow);tooltipWindow=nullptr;
    }
    tooltipInfoSize=0;return false;
}
void syncZoomTrack(HWND hwnd){
    if(zoomTrack&&image.width)SendMessageW(zoomTrack,TBM_SETPOS,TRUE,cpv::zoom_model::to_position(zoom>0?zoom:fit(hwnd),fit(hwnd)));
}
void refreshButtons(){
    for(auto b:buttons){
        const bool enabled=image.width!=0;
        if((IsWindowEnabled(b)!=FALSE)!=enabled)EnableWindow(b,enabled?TRUE:FALSE);
        if(tooltipWindow&&GetDlgCtrlID(b)==CmdToggleFit){
            auto t=toolInfo(GetParent(b),b);
            SendMessageW(tooltipWindow,TTM_UPDATETIPTEXTW,0,reinterpret_cast<LPARAM>(&t));
        }
        InvalidateRect(b,nullptr,FALSE);
    }
    if(!buttons.empty())syncZoomTrack(GetParent(buttons.front()));
}
LRESULT CALLBACK buttonSubclass(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp,UINT_PTR id,DWORD_PTR){
    if(msg==WM_MOUSEMOVE&&IsWindowEnabled(hwnd)&&hotButton!=hwnd){
        auto old=hotButton;hotButton=hwnd;
        TRACKMOUSEEVENT t{sizeof(t),TME_LEAVE,hwnd,0};TrackMouseEvent(&t);
        if(old)InvalidateRect(old,nullptr,FALSE);
        InvalidateRect(hwnd,nullptr,FALSE);
    }else if(msg==WM_MOUSELEAVE||msg==WM_ENABLE||msg==WM_NCDESTROY){
        if(hotButton==hwnd){hotButton=nullptr;InvalidateRect(hwnd,nullptr,FALSE);}
        if(msg==WM_NCDESTROY)RemoveWindowSubclass(hwnd,buttonSubclass,id);
    }
    return DefSubclassProc(hwnd,msg,wp,lp);
}
void closeZoomPopup(){
    if(zoomPopup)DestroyWindow(zoomPopup);
}
LRESULT CALLBACK zoomTrackSubclass(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp,UINT_PTR id,DWORD_PTR){
    if(msg==WM_KEYDOWN&&wp==VK_ESCAPE){
        auto parent=GetParent(hwnd);auto owner=GetWindow(parent,GW_OWNER);
        PostMessageW(parent,WM_CLOSE,0,0);if(owner)SetFocus(owner);return 0;
    }
    if(msg==WM_NCDESTROY)RemoveWindowSubclass(hwnd,zoomTrackSubclass,id);
    return DefSubclassProc(hwnd,msg,wp,lp);
}
LRESULT CALLBACK zoomPopupProc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp){
    switch(msg){
    case WM_CREATE:{
        RECT r{};GetClientRect(hwnd,&r);
        zoomTrack=CreateWindowExW(0,TRACKBAR_CLASSW,L"Zoom",WS_CHILD|WS_VISIBLE|WS_TABSTOP|TBS_VERT|TBS_NOTICKS,
            px(5),px(5),std::max(1L,r.right-px(10)),std::max(1L,r.bottom-px(10)),hwnd,nullptr,GetModuleHandleW(nullptr),nullptr);
        if(!zoomTrack)return -1;
        if(!SetWindowSubclass(zoomTrack,zoomTrackSubclass,1,0))return -1;
        SendMessageW(zoomTrack,TBM_SETRANGE,TRUE,MAKELPARAM(0,cpv::zoom_model::steps));
        SendMessageW(zoomTrack,TBM_SETPAGESIZE,0,10);
        SendMessageW(zoomTrack,TBM_SETLINESIZE,0,1);
        return 0;
    }
    case WM_VSCROLL:
        if(reinterpret_cast<HWND>(lp)==zoomTrack){
            auto owner=GetWindow(hwnd,GW_OWNER);
            if(owner&&image.width){
                int pos=static_cast<int>(SendMessageW(zoomTrack,TBM_GETPOS,0,0));
                const bool wasFit=zoom==0;
                zoom=pos==cpv::zoom_model::steps?0:cpv::zoom_model::from_position(pos,fit(owner));
                clampPan(owner);if(wasFit!=(zoom==0))refreshButtons();invalidateView(owner);
            }
            return 0;
        }
        break;
    case WM_ACTIVATE:
        if(LOWORD(wp)==WA_INACTIVE)PostMessageW(hwnd,WM_CLOSE,0,0);
        return 0;
    case WM_CLOSE:DestroyWindow(hwnd);return 0;
    case WM_NCDESTROY:zoomTrack=nullptr;zoomPopup=nullptr;break;
    }
    return DefWindowProcW(hwnd,msg,wp,lp);
}
bool createZoomPopup(HWND hwnd,bool visible){
    if(!image.width||buttons.empty()||full)return false;
    if(zoomPopup)return true;
    WNDCLASSW wc{};wc.lpfnWndProc=zoomPopupProc;wc.hInstance=GetModuleHandleW(nullptr);
    wc.lpszClassName=L"CPVNativeZoomPopup";wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);wc.hbrBackground=GetSysColorBrush(COLOR_BTNFACE);
    if(!RegisterClassW(&wc)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)return false;
    RECT button{};if(!GetWindowRect(buttons.front(),&button))return false;
    const int w=px(48),h=px(165);
    int x=(button.left+button.right-w)/2,y=button.top-h-px(3);
    MONITORINFO mi{sizeof(mi)};
    if(GetMonitorInfoW(MonitorFromWindow(hwnd,MONITOR_DEFAULTTONEAREST),&mi)){
        x=std::clamp(x,static_cast<int>(mi.rcWork.left),std::max(static_cast<int>(mi.rcWork.left),static_cast<int>(mi.rcWork.right)-w));
        if(y<mi.rcWork.top)y=button.bottom+px(3);
        y=std::clamp(y,static_cast<int>(mi.rcWork.top),std::max(static_cast<int>(mi.rcWork.top),static_cast<int>(mi.rcWork.bottom)-h));
    }
    zoomPopup=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_TOPMOST,wc.lpszClassName,L"Zoom",
        WS_POPUP|WS_BORDER,x,y,w,h,hwnd,nullptr,wc.hInstance,nullptr);
    if(!zoomPopup){zoomTrack=nullptr;return false;}
    syncZoomTrack(hwnd);
    if(visible){
        if(tooltipWindow)SendMessageW(tooltipWindow,TTM_POP,0,0);
        ShowWindow(zoomPopup,SW_SHOW);SetFocus(zoomTrack);
    }
    return true;
}
void toggleZoomPopup(HWND hwnd){
    if(zoomPopup)closeZoomPopup();else createZoomPopup(hwnd,true);
}
bool drawOriginal(const DRAWITEMSTRUCT& d){
    try{
        auto spec=sheetFor(static_cast<int>(d.CtlID));
        auto state=(d.itemState&ODS_DISABLED)?art::State::disabled:(d.itemState&ODS_SELECTED)?art::State::pressed:hotButton==d.hwndItem?art::State::hover:art::State::normal;
        const auto frame=art::frame(getSheet(spec),spec,state);
        const auto l=panelLayout();
        auto pixels=panelBackground(dpi>=120,GetSysColor(COLOR_BTNFACE));
        unsigned i=0;while(i<7&&originalIds[i]!=static_cast<int>(d.CtlID))++i;
        if(i>=7)return false;
        auto pos=l.buttons[i];
        if(frame.width!=pos.width||frame.height!=pos.height)return false;
        art::blend_at(pixels,frame,pos.x,pos.y);
        RECT r=d.rcItem;
        auto target=panelRect(GetParent(d.hwndItem));
        MapWindowPoints(GetParent(d.hwndItem),d.hwndItem,reinterpret_cast<POINT*>(&target),2);
        int saved=SaveDC(d.hDC);
        if(!saved)return false;
        IntersectClipRect(d.hDC,r.left,r.top,r.right,r.bottom);
        paintPanel(d.hDC,pixels,target);
        RestoreDC(d.hDC,saved);
        if(d.itemState&ODS_FOCUS){InflateRect(&r,-2,-2);DrawFocusRect(d.hDC,&r);}
        return true;
    }catch(...){return false;}
}
#endif
RECT viewRect(HWND hwnd){RECT r{};GetClientRect(hwnd,&r);if(!full)r.bottom=std::max(0L,r.bottom-px(66));return r;}
void invalidateView(HWND hwnd){const RECT view=viewRect(hwnd);InvalidateRect(hwnd,&view,FALSE);}
void resetView(){zoom=0;pan={};wheelRemainder=0;}
void layout(HWND hwnd){
    RECT r{};GetClientRect(hwnd,&r);
#ifdef CPV_EMBEDDED_GRAPHICS
    const auto l=panelLayout();const auto target=panelRect(hwnd);
    for(std::size_t i=0;i<buttons.size()&&i<l.buttons.size();++i){
        const auto b=buttons[i];const auto pos=l.buttons[i];
        auto dx=[&](unsigned x){return target.left+MulDiv(static_cast<int>(x),target.right-target.left,static_cast<int>(l.width));};
        auto dy=[&](unsigned y){return target.top+MulDiv(static_cast<int>(y),target.bottom-target.top,static_cast<int>(l.height));};
        ShowWindow(b,full?SW_HIDE:SW_SHOWNA);
        MoveWindow(b,dx(pos.x),dy(pos.y),std::max(1L,dx(pos.x+pos.width)-dx(pos.x)),std::max(1L,dy(pos.y+pos.height)-dy(pos.y)),TRUE);
    }
#else
    int total=std::min<int>(r.right,px(360)),x=(r.right-total)/2;
    for(std::size_t i=0;i<buttons.size();++i){
        int left=x+MulDiv(total,static_cast<int>(i),8),right=x+MulDiv(total,static_cast<int>(i+1),8);
        int h=px(i==4?46:36);
        ShowWindow(buttons[i],full?SW_HIDE:SW_SHOWNA);
        MoveWindow(buttons[i],left,std::max(0L,r.bottom-px(33)-h/2),std::max(1,right-left),h,TRUE);
    }
#endif
}
UINT_PTR newViewerTimer(HWND hwnd,UINT interval){
    const auto id=nextSlideTimer++;
    if(nextSlideTimer<100)nextSlideTimer=100;
    return SetTimer(hwnd,id,interval,nullptr);
}
void stopAnimationTimer(HWND hwnd) noexcept{
    if(animationTimer)KillTimer(hwnd,animationTimer);
    animationTimer=0;
}
void clearAnimation(HWND hwnd) noexcept{
    stopAnimationTimer(hwnd);animation.reset();animationTurns=0;
}
cpv::Image oriented(const cpv::Image& source,unsigned turns){
    turns%=4;if(!turns)return source;
    cpv::Image out{turns%2?source.height:source.width,turns%2?source.width:source.height,std::vector<std::uint8_t>(source.pixels.size())};
    for(std::uint32_t y=0;y<source.height;++y)for(std::uint32_t x=0;x<source.width;++x){
        auto nx=turns==1?source.height-1-y:turns==2?source.width-1-x:y;
        auto ny=turns==1?x:turns==2?source.height-1-y:source.width-1-x;
        auto from=(std::size_t(y)*source.width+x)*4,to=(std::size_t(ny)*out.width+nx)*4;
        std::copy_n(source.pixels.data()+from,4,out.pixels.data()+to);
    }
    return out;
}
void advanceAnimation(HWND hwnd){
    stopAnimationTimer(hwnd);
    if(!animation)return;
    try{
        if(!animation->advance())return;
        auto next=oriented(animation->image(),animationTurns);
        resetAlphaDisplay();imageHasAlpha=hasTransparency(next);image=std::move(next);
        animationTimer=newViewerTimer(hwnd,animation->delay_ms());
        invalidateView(hwnd);
    }catch(const std::exception&){
        // Retain last displayed pixels if allocation or composition fails.
        stopAnimationTimer(hwnd);
    }
}
void stopSlide(HWND hwnd){
    if(slideTimer)KillTimer(hwnd,slideTimer);
    slideTimer=0;slideshow=false;
}
void cancelDrag(HWND hwnd){
    dragging=false;
    if(GetCapture()==hwnd)ReleaseCapture();
}
bool setStyle(HWND hwnd,LONG_PTR style){
    SetLastError(0);
    return SetWindowLongPtrW(hwnd,GWL_STYLE,style)!=0||GetLastError()==0;
}
bool restoreWindow(HWND hwnd){
    bool ok=true;
    auto record=[&](const char* stage){if(ok){fullStage=stage;fullError=GetLastError();}ok=false;};
    if(!setStyle(hwnd,savedStyle))record("restore style");
    if(!SetMenu(hwnd,savedMenu))record("restore menu");
    if(savedVisible){
        if(!SetWindowPlacement(hwnd,&savedPlacement))record("restore placement");
        if(!SetWindowPos(hwnd,nullptr,0,0,0,0,SWP_FRAMECHANGED|SWP_NOMOVE|SWP_NOSIZE|SWP_NOZORDER|SWP_NOOWNERZORDER|SWP_NOACTIVATE))record("restore frame");
    }else{
        // SetWindowPlacement can make a hidden diagnostic window visible.
        // Restore its actual screen rectangle without showing it.
        if(!SetWindowPos(hwnd,nullptr,savedBounds.left,savedBounds.top,savedBounds.right-savedBounds.left,savedBounds.bottom-savedBounds.top,
            SWP_FRAMECHANGED|SWP_NOZORDER|SWP_NOOWNERZORDER|SWP_NOACTIVATE|SWP_HIDEWINDOW))record("restore hidden bounds");
    }
    return ok;
}
void refreshFullMode(HWND hwnd){
    resetView();layout(hwnd);
#ifdef CPV_EMBEDDED_GRAPHICS
    if(tooltipWindow){
        SendMessageW(tooltipWindow,TTM_POP,0,0);
        SendMessageW(tooltipWindow,TTM_ACTIVATE,!full,0);
    }
    refreshButtons();
#endif
    InvalidateRect(hwnd,nullptr,FALSE);
}
bool setFull(HWND hwnd,bool on){
    if(full==on)return true;
    fullStage="begin";fullError=0;
    cancelDrag(hwnd);
#ifdef CPV_EMBEDDED_GRAPHICS
    closeZoomPopup();
#endif
    if(on){
        savedStyle=GetWindowLongPtrW(hwnd,GWL_STYLE);
        savedVisible=(savedStyle&WS_VISIBLE)!=0;
        savedPlacement.length=sizeof(savedPlacement);
        fullStage="save placement";
        if(!GetWindowPlacement(hwnd,&savedPlacement)||!GetWindowRect(hwnd,&savedBounds)){fullError=GetLastError();return false;}
        MONITORINFO mi{sizeof(mi)};
        fullStage="monitor info";
        if(!GetMonitorInfoW(MonitorFromWindow(hwnd,MONITOR_DEFAULTTONEAREST),&mi)){fullError=GetLastError();return false;}
        savedMenu=GetMenu(hwnd);
        full=true;
        // Preserve visibility and other unrelated flags. Remove only frame chrome.
        auto style=savedStyle&~static_cast<LONG_PTR>(WS_OVERLAPPEDWINDOW);
        fullStage="remove menu";
        bool entered=SetMenu(hwnd,nullptr)!=FALSE;
        if(entered){fullStage="remove frame";entered=setStyle(hwnd,style);}
        if(entered){
            fullStage="position fullscreen";
            entered=SetWindowPos(hwnd,HWND_TOP,mi.rcMonitor.left,mi.rcMonitor.top,mi.rcMonitor.right-mi.rcMonitor.left,mi.rcMonitor.bottom-mi.rcMonitor.top,SWP_FRAMECHANGED|SWP_NOOWNERZORDER|SWP_NOACTIVATE)!=FALSE;
        }
        if(!entered){
            fullError=GetLastError();
            const auto stage=fullStage;const auto error=fullError;
            full=false;restoreWindow(hwnd);fullStage=stage;fullError=error;
            if(GetMenu(hwnd)==savedMenu)savedMenu=nullptr;
            refreshFullMode(hwnd);return false;
        }
    }else{
        stopSlide(hwnd);full=false;
        const bool ok=restoreWindow(hwnd);
        if(GetMenu(hwnd)==savedMenu)savedMenu=nullptr;
        refreshFullMode(hwnd);if(ok)fullStage="exit PASS";return ok;
    }
    refreshFullMode(hwnd);fullStage="enter PASS";return true;
}
bool startSlide(HWND hwnd){
    if(slideshow)return true;
    if(!image.width)return false;
    const bool wasFull=full;
    if(!setFull(hwnd,true))return false;
    // Unique timer IDs make already queued WM_TIMER messages harmless after restart.
    slideTimer=newViewerTimer(hwnd,slideIntervalMs);
    slideshow=slideTimer!=0;
    if(!slideshow&&!wasFull)setFull(hwnd,false);
    return slideshow;
}

#ifdef CPV_EMBEDDED_GRAPHICS
bool showGraphic(HWND hwnd,std::size_t index){
    try{
        auto next=cpv::embedded_graphics_image(index);
        auto title=L"Original graphics preview #"+std::to_wstring(index)+L" ("+std::to_wstring(next.width)+L"x"+std::to_wstring(next.height)+L") - "+app;
        clearAnimation(hwnd);resetAlphaDisplay();imageHasAlpha=hasTransparency(next);image=std::move(next);graphicsPreview=true;graphicIndex=index;current.clear();resetView();
        SetWindowTextW(hwnd,title.c_str());refreshButtons();InvalidateRect(hwnd,nullptr,FALSE);return true;
    }catch(...){MessageBoxW(hwnd,L"Cannot decode embedded graphic.",app,MB_OK|MB_ICONWARNING);return false;}
}
#endif
bool load(HWND hwnd,const std::wstring& path,bool quiet=false) {
    try {
        auto absolutePath=std::filesystem::absolute(path).wstring();
        auto data=cpv::read_image_bytes(std::filesystem::path(absolutePath));
        std::unique_ptr<ViewerPlayback> pending;
        cpv::Image next;
        if(cpv::has_apng_control(data)){
            pending=std::make_unique<ViewerPlayback>(cpv::decode_apng(data));next=pending->image();
        }else if(cpv::has_gif_signature(data)){
            pending=std::make_unique<ViewerPlayback>(cpv::decode_gif(data));next=pending->image();
            if(pending->finished())pending.reset(); // single-frame GIF: no timer
        }else if(cpv::has_webp_signature(data)){
            const auto c=cpv::parse_webp(data);
            if(c.animated){
                pending=std::make_unique<ViewerPlayback>(cpv::decode_webp_animation(data));next=pending->image();
                if(pending->finished())pending.reset();
            }else next=cpv::decode_webp_frame(data,c.frames.front());
        }else next=cpv::decode_image(data);
        auto title=std::filesystem::path(absolutePath).filename().wstring()+L" - "+app;
        const bool transparent=hasTransparency(next);
        const auto timer=pending?newViewerTimer(hwnd,pending->delay_ms()):0;
        if(pending&&!timer)throw std::runtime_error("Animation timer");
        // No state changes until decoding, title, first frame and timer succeed.
        clearAnimation(hwnd);animation=std::move(pending);animationTimer=timer;
        resetAlphaDisplay();image=std::move(next);imageHasAlpha=transparent;current=std::move(absolutePath);resetView();
#ifdef CPV_EMBEDDED_GRAPHICS
        graphicsPreview=false;closeZoomPopup();
#endif
        SetWindowTextW(hwnd,title.c_str());
#ifdef CPV_EMBEDDED_GRAPHICS
        refreshButtons();
#endif
        InvalidateRect(hwnd,nullptr,FALSE);return true;
    } catch(const std::exception&) {
        if(!quiet)MessageBoxW(hwnd,L"Cannot open image. Supported formats: uncompressed 24/32-bit BMP, sequential JPEG (SOF0/SOF1, 8-bit samples), progressive JPEG, PNG, APNG, GIF, WebP, TIFF and BigTIFF (supported profiles). The image may be damaged, unsupported, or exceed memory limits.",app,MB_OK|MB_ICONWARNING);
        return false;
    }
}
void choose(HWND hwnd) {
    wchar_t path[32768]{};
    OPENFILENAMEW o{}; o.lStructSize=sizeof(o); o.hwndOwner=hwnd;
    o.lpstrFilter=L"Supported images (*.bmp;*.jpg;*.jpeg;*.png;*.apng;*.gif;*.webp;*.tif;*.tiff;*.btf;*.tf8;*.bigtiff)\0*.bmp;*.jpg;*.jpeg;*.png;*.apng;*.gif;*.webp;*.tif;*.tiff;*.btf;*.tf8;*.bigtiff\0JPEG images (*.jpg;*.jpeg)\0*.jpg;*.jpeg\0PNG / APNG images (*.png;*.apng)\0*.png;*.apng\0GIF images (*.gif)\0*.gif\0WebP images (*.webp)\0*.webp\0TIFF / BigTIFF (*.tif;*.tiff;*.btf;*.tf8;*.bigtiff)\0*.tif;*.tiff;*.btf;*.tf8;*.bigtiff\0Bitmap images (*.bmp)\0*.bmp\0All files\0*.*\0";
    o.lpstrFile=path; o.nMaxFile=32768; o.Flags=OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR|OFN_DONTADDTORECENT;
    if(GetOpenFileNameW(&o)) load(hwnd,path);
}
bool supportedExtension(const std::wstring& name){
    const auto ext=std::filesystem::path(name).extension().wstring();
    for(const auto* value:{L".bmp",L".jpg",L".jpeg",L".png",L".apng",L".gif",L".webp",L".tif",L".tiff",L".btf",L".tf8",L".bigtiff"})
        if(CompareStringOrdinal(ext.c_str(),-1,value,-1,TRUE)==CSTR_EQUAL)return true;
    return false;
}
bool navigate(HWND hwnd,int delta,bool wrap=false,bool quiet=false) {
    #ifdef CPV_EMBEDDED_GRAPHICS
    if(graphicsPreview){
        const auto n=cpv::embedded_graphics_count();if(!n)return false;
        auto i=static_cast<std::ptrdiff_t>(graphicIndex)+delta;
        if(wrap)i=(i+static_cast<std::ptrdiff_t>(n))%static_cast<std::ptrdiff_t>(n);
        if(i<0||i>=static_cast<std::ptrdiff_t>(n))return false;
        return showGraphic(hwnd,static_cast<std::size_t>(i));
    }
    #endif
    if(current.empty()) return false;
    try {
        auto path=std::filesystem::absolute(current);
        auto dir=path.parent_path();
        WIN32_FIND_DATAW fd{};
        HANDLE h=FindFirstFileW((dir/L"*").c_str(),&fd);
        if(h==INVALID_HANDLE_VALUE) return false;
        struct Guard { HANDLE h; ~Guard(){FindClose(h);} } guard{h};
        std::vector<std::wstring> list;
        const auto name=path.filename().wstring();
        do {
            if(!(fd.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)){
                std::wstring candidate=fd.cFileName;
                if(supportedExtension(candidate)||candidate==name)list.emplace_back(std::move(candidate));
            }
        } while(FindNextFileW(h,&fd));
        if(GetLastError()!=ERROR_NO_MORE_FILES)return false;
        if(list.empty()) return false;
        auto less=[](const auto& a,const auto& b){return CompareStringOrdinal(a.c_str(),-1,b.c_str(),-1,TRUE)==CSTR_LESS_THAN;};
        std::sort(list.begin(),list.end(),[&](const auto& a,const auto& b){return less(a,b)||(!less(b,a)&&a<b);});
        auto it=std::find(list.begin(),list.end(),name);
        if(it==list.end())it=std::find_if(list.begin(),list.end(),[&](const auto& n){return CompareStringOrdinal(n.c_str(),-1,name.c_str(),-1,TRUE)==CSTR_EQUAL;});
        if(it==list.end()) return false;
        if(delta!=1&&delta!=-1)return false;
        const auto origin=static_cast<std::ptrdiff_t>(it-list.begin());
        const auto count=static_cast<std::ptrdiff_t>(list.size());
        auto index=origin;
        for(std::ptrdiff_t attempt=0;attempt<count-1;++attempt){
            index+=delta;
            if(wrap)index=(index+count)%count;
            if(index<0||index>=count||index==origin)break;
            if(load(hwnd,(dir/list[static_cast<std::size_t>(index)]).wstring(),true))return true;
        }
    } catch(const std::exception&) { if(!quiet)MessageBoxW(hwnd,L"Cannot enumerate folder.",app,MB_OK|MB_ICONWARNING); }
    return false;
}
double fit(HWND hwnd) {
    RECT r=viewRect(hwnd);
    if(!image.width) return 1;
    return std::max(0.00001,std::min({1.0,double(std::max(1L,r.right))/image.width,double(std::max(1L,r.bottom))/image.height}));
}
void clampPan(HWND hwnd){
    RECT r=viewRect(hwnd);double z=zoom>0?zoom:fit(hwnd);
    LONG bx=static_cast<LONG>(std::max(0.0,(image.width*z-r.right)/2));
    LONG by=static_cast<LONG>(std::max(0.0,(image.height*z-r.bottom)/2));
    pan.x=std::clamp(pan.x,-bx,bx);pan.y=std::clamp(pan.y,-by,by);
}
void scale(HWND hwnd,double factor) {
    if(!image.width) return;
    const auto f=fit(hwnd);
    const auto z=cpv::zoom_model::apply_factor(zoom>0?zoom:f,factor,f);
    const bool wasFit=zoom==0;
    zoom=z==f?0:z;clampPan(hwnd);
#ifdef CPV_EMBEDDED_GRAPHICS
    if(wasFit!=(zoom==0))refreshButtons();else syncZoomTrack(hwnd);
#endif
    invalidateView(hwnd);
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
        resetAlphaDisplay();image=std::move(out);if(animation)animationTurns=(animationTurns+(clockwise?1u:3u))%4;resetView();
#ifdef CPV_EMBEDDED_GRAPHICS
        closeZoomPopup();refreshButtons();
#endif
        InvalidateRect(hwnd,nullptr,FALSE);
    } catch(const std::exception&) { MessageBoxW(hwnd,L"Not enough memory to rotate.",app,MB_OK|MB_ICONWARNING); }
}
void drawButton(const DRAWITEMSTRUCT& d){
    HDC dc=d.hDC;RECT r=d.rcItem;FillRect(dc,&r,GetSysColorBrush(COLOR_BTNFACE));
    #ifdef CPV_EMBEDDED_GRAPHICS
    if(drawOriginal(d))return;
    #endif
    int cx=(r.left+r.right)/2,cy=(r.top+r.bottom)/2;
    COLORREF ink=RGB(39,80,117);
    HPEN pen=CreatePen(PS_SOLID,std::max(1,px(2)),ink);
    HBRUSH brush=CreateSolidBrush((d.itemState&ODS_SELECTED)?RGB(189,211,230):RGB(232,241,250));
    auto oldPen=SelectObject(dc,pen),oldBrush=SelectObject(dc,brush);
    int rad=std::min<int>(px(d.CtlID==Slide?21:15),std::max(1L,(r.right-r.left)/2-1));
    Ellipse(dc,cx-rad,cy-rad,cx+rad,cy+rad);
    auto line=[&](int x1,int y1,int x2,int y2){MoveToEx(dc,cx+px(x1),cy+px(y1),nullptr);LineTo(dc,cx+px(x2),cy+px(y2));};
    auto triangle=[&](int dir){POINT p[]={{cx+px(dir*7),cy},{cx-px(dir*5),cy-px(7)},{cx-px(dir*5),cy+px(7)}};HBRUSH fill=CreateSolidBrush(ink);auto old=SelectObject(dc,fill);Polygon(dc,p,3);SelectObject(dc,old);DeleteObject(fill);};
    switch(d.CtlID){
    case Previous:triangle(-1);break;
    case Next:case Slide:triangle(1);break;
    case ZoomIn:case ZoomOut:
        SelectObject(dc,GetStockObject(NULL_BRUSH));Ellipse(dc,cx-px(8),cy-px(8),cx+px(4),cy+px(4));line(3,3,9,9);line(-6,-2,2,-2);if(d.CtlID==ZoomIn)line(-2,-6,-2,2);break;
    case Fit:
        SelectObject(dc,GetStockObject(NULL_BRUSH));Rectangle(dc,cx-px(9),cy-px(6),cx+px(9),cy+px(6));line(-9,-6,-5,-2);line(9,6,5,2);break;
    case Rotate:case RotateBack:{
        const int sign=d.CtlID==Rotate?1:-1;
        Arc(dc,cx-px(8),cy-px(8),cx+px(8),cy+px(8),cx+px(sign*6),cy-px(5),cx+px(sign*8),cy+px(3));
        line(sign*8,3,sign*8,-3);line(sign*8,3,sign*2,3);break;}
    }
    SelectObject(dc,oldBrush);SelectObject(dc,oldPen);DeleteObject(brush);DeleteObject(pen);
    if(d.itemState&ODS_FOCUS){InflateRect(&r,-2,-2);DrawFocusRect(dc,&r);}
}
void paintClient(HWND hwnd,HDC dc){
        RECT r{}; GetClientRect(hwnd,&r); RECT view=viewRect(hwnd);
        HBRUSH bg=CreateSolidBrush(full?RGB(0,0,0):RGB(238,243,249));FillRect(dc,&view,bg);DeleteObject(bg);
        RECT toolbar=r;toolbar.top=view.bottom;
        if(RectVisible(dc,&toolbar))FillRect(dc,&toolbar,GetSysColorBrush(COLOR_BTNFACE));
#ifdef CPV_EMBEDDED_GRAPHICS
        if(!full&&RectVisible(dc,&toolbar)){
            try{auto panel=panelBackground(dpi>=120,GetSysColor(COLOR_BTNFACE));paintPanel(dc,panel,panelRect(hwnd));}catch(...){}
        }
#endif
        if(!RectVisible(dc,&view))return;
        if(image.width && view.bottom>0) {
            double z=zoom>0?zoom:fit(hwnd);
            int w=std::max(1,int(std::min(100000000.0,image.width*z))), h=std::max(1,int(std::min(100000000.0,image.height*z)));
            BITMAPINFO bi{};bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);bi.bmiHeader.biWidth=static_cast<LONG>(image.width);
            bi.bmiHeader.biHeight=-static_cast<LONG>(image.height);bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;bi.bmiHeader.biCompression=BI_RGB;
            int saved=SaveDC(dc);IntersectClipRect(dc,0,0,view.right,view.bottom);
            SetStretchBltMode(dc,HALFTONE);SetBrushOrgEx(dc,0,0,nullptr);
            const auto* display=image.pixels.data();
            if(imageHasAlpha){
                try{
                    if(alphaDisplay.empty()||alphaDisplayFull!=full){
                        alphaDisplay=image.pixels;
                        const unsigned bg[]={full?0u:249u,full?0u:243u,full?0u:238u};
                        for(std::size_t i=0;i<alphaDisplay.size();i+=4){
                            const unsigned alpha=alphaDisplay[i+3];
                            for(unsigned c=0;c<3;++c)alphaDisplay[i+c]=static_cast<std::uint8_t>((unsigned(alphaDisplay[i+c])*alpha+bg[c]*(255-alpha)+127)/255);
                            alphaDisplay[i+3]=255;
                        }
                        alphaDisplayFull=full;
                    }
                    display=alphaDisplay.data();
                }catch(...){resetAlphaDisplay();if(saved)RestoreDC(dc,saved);return;}
            }
            StretchDIBits(dc,(view.right-w)/2+pan.x,(view.bottom-h)/2+pan.y,w,h,0,0,image.width,image.height,display,&bi,DIB_RGB_COLORS,SRCCOPY);
            if(saved) RestoreDC(dc,saved);
        } else { SetBkMode(dc,TRANSPARENT); DrawTextW(dc,L"Open or drop an image",-1,&view,DT_CENTER|DT_VCENTER|DT_SINGLELINE); }
        return;
    }

class ClientBackBuffer {
    HDC dc_{};
    HBITMAP bitmap_{};
    HGDIOBJ old_{};
    LONG width_{},height_{};
public:
    ClientBackBuffer()=default;
    ClientBackBuffer(const ClientBackBuffer&)=delete;
    ClientBackBuffer& operator=(const ClientBackBuffer&)=delete;
    ~ClientBackBuffer(){reset();}
    void reset() noexcept{
        if(dc_&&old_)SelectObject(dc_,old_);
        if(bitmap_)DeleteObject(bitmap_);
        if(dc_)DeleteDC(dc_);
        dc_=nullptr;bitmap_=nullptr;old_=nullptr;width_=height_=0;
    }
    bool ensure(LONG w,LONG h) noexcept{
        if(w<=0||h<=0||std::uint64_t(w)*h>256u*1024u*1024u/4)return false;
        if(dc_&&w==width_&&h==height_)return true;
        reset();
        dc_=CreateCompatibleDC(nullptr);
        if(!dc_)return false;
        BITMAPINFO bi{};bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
        bi.bmiHeader.biWidth=w;bi.bmiHeader.biHeight=-h;
        bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;bi.bmiHeader.biCompression=BI_RGB;
        void* pixels=nullptr;
        bitmap_=CreateDIBSection(dc_,&bi,DIB_RGB_COLORS,&pixels,nullptr,0);
        if(!bitmap_||!pixels){reset();return false;}
        auto old=SelectObject(dc_,bitmap_);
        if(!old||old==HGDI_ERROR){reset();return false;}
        old_=old;width_=w;height_=h;
        return true;
    }
    HDC dc() const noexcept{return dc_;}
    HBITMAP bitmap() const noexcept{return bitmap_;}
};
ClientBackBuffer clientBackBuffer;
bool paintBuffered(HWND hwnd,HDC destination,const RECT& dirty){
    RECT client{},area{};GetClientRect(hwnd,&client);
    if(!IntersectRect(&area,&client,&dirty))return true;
    if(!clientBackBuffer.ensure(client.right,client.bottom))return false;
    HDC memory=clientBackBuffer.dc();
    const int saved=SaveDC(memory);
    if(!saved)return false;
    if(IntersectClipRect(memory,area.left,area.top,area.right,area.bottom)==ERROR){
        RestoreDC(memory,saved);return false;
    }
    paintClient(hwnd,memory);
    RestoreDC(memory,saved);
    return BitBlt(destination,area.left,area.top,area.right-area.left,area.bottom-area.top,
                  memory,area.left,area.top,SRCCOPY)!=FALSE;
}

LRESULT CALLBACK proc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp) {
    switch(msg) {
    case WM_CREATE: {
        auto menu=CreateMenu(); auto file=CreatePopupMenu();
        AppendMenuW(file,MF_STRING,Open,L"&Open...\tCtrl+O");
        AppendMenuW(menu,MF_POPUP,reinterpret_cast<UINT_PTR>(file),L"&File"); SetMenu(hwnd,menu);
        auto view=CreatePopupMenu();
        AppendMenuW(view,MF_STRING,Fit,L"&Fit to window\t0");AppendMenuW(view,MF_STRING,Actual,L"Actual size\t1");
        AppendMenuW(view,MF_STRING,Full,L"Full screen\tF11");AppendMenuW(view,MF_STRING,Slide,L"Slide show\tF5");
        AppendMenuW(menu,MF_POPUP,reinterpret_cast<UINT_PTR>(view),L"&View");AppendMenuW(menu,MF_STRING,About,L"&About");DrawMenuBar(hwnd);
        HDC screen=GetDC(hwnd);if(screen){dpi=std::max(96,GetDeviceCaps(screen,LOGPIXELSX));ReleaseDC(hwnd,screen);}
#ifdef CPV_EMBEDDED_GRAPHICS
        const wchar_t* labels[]={L"Zoom",L"Actual size / Fit",L"Previous",L"Slide show",L"Next",L"Rotate left",L"Rotate right"};
        for(unsigned i=0;i<7;++i){
            creationIndex=i;creationStage="CreateWindowW(BUTTON)";SetLastError(0);
            auto b=CreateWindowW(L"BUTTON",labels[i],WS_CHILD|WS_VISIBLE|BS_OWNERDRAW|WS_DISABLED,
                0,0,0,0,hwnd,reinterpret_cast<HMENU>(static_cast<INT_PTR>(originalIds[i])),GetModuleHandleW(nullptr),nullptr);
            if(!b){creationError=GetLastError();return -1;}
            creationStage="SetWindowSubclass";SetLastError(0);
            if(!SetWindowSubclass(b,buttonSubclass,1,0)){creationError=GetLastError();return -1;}
            buttons.push_back(b);
        }
        creationStage="WM_CREATE PASS";creationError=0;
#else
        const wchar_t* labels[]={L"Zoom out",L"Zoom in",L"Fit to window",L"Previous",L"Slide show",L"Next",L"Rotate left",L"Rotate right"};
        const int ids[]={ZoomOut,ZoomIn,Fit,Previous,Slide,Next,RotateBack,Rotate};
        for(int i=0;i<8;++i) buttons.push_back(CreateWindowW(L"BUTTON",labels[i],WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,
          0,0,0,0,hwnd,reinterpret_cast<HMENU>(static_cast<INT_PTR>(ids[i])),GetModuleHandleW(nullptr),nullptr));
        #endif
        layout(hwnd);DragAcceptFiles(hwnd,TRUE); return 0;
    }
    case WM_GETMINMAXINFO:
        if(!full&&lp){
            RECT r{0,0,px(360),px(240)};
            if(AdjustWindowRectEx(&r,static_cast<DWORD>(GetWindowLongPtrW(hwnd,GWL_STYLE)),GetMenu(hwnd)!=nullptr,static_cast<DWORD>(GetWindowLongPtrW(hwnd,GWL_EXSTYLE)))){
                auto* info=reinterpret_cast<MINMAXINFO*>(lp);
                info->ptMinTrackSize.x=std::max(info->ptMinTrackSize.x,r.right-r.left);
                info->ptMinTrackSize.y=std::max(info->ptMinTrackSize.y,r.bottom-r.top);
            }
        }
        return 0;
    case WM_SIZE:
#ifdef CPV_EMBEDDED_GRAPHICS
        closeZoomPopup();
#endif
        layout(hwnd);clampPan(hwnd);InvalidateRect(hwnd,nullptr,FALSE);return 0;
    case WM_DRAWITEM:if(lp){drawButton(*reinterpret_cast<const DRAWITEMSTRUCT*>(lp));return TRUE;}return 0;
    case WM_LBUTTONDOWN:
        if(image.width && zoom>fit(hwnd) && GET_Y_LPARAM(lp)<viewRect(hwnd).bottom){dragging=true;lastMouse={GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};SetCapture(hwnd);SetCursor(LoadCursorW(nullptr,IDC_SIZEALL));}return 0;
    case WM_MOUSEMOVE:
        if(dragging){POINT p{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};const POINT before=pan;pan.x+=p.x-lastMouse.x;pan.y+=p.y-lastMouse.y;lastMouse=p;clampPan(hwnd);if(pan.x!=before.x||pan.y!=before.y)invalidateView(hwnd);}return 0;
    case WM_LBUTTONUP:if(dragging){dragging=false;ReleaseCapture();}return 0;
    case WM_CAPTURECHANGED:dragging=false;return 0;
    case WM_TIMER:
        if(animationTimer&&wp==animationTimer){advanceAnimation(hwnd);return 0;}
        if(slideshow&&slideTimer&&wp==slideTimer){
            if(!navigate(hwnd,1,true,true)){
                stopSlide(hwnd);setFull(hwnd,false);
            }
        }
        return 0;
    case WM_DROPFILES: {
        auto drop=reinterpret_cast<HDROP>(wp);
        UINT n=DragQueryFileW(drop,0,nullptr,0);
        std::wstring path(n+1,L'\0'); DragQueryFileW(drop,0,path.data(),n+1); DragFinish(drop);
        path.resize(n); if(n) load(hwnd,path); return 0;
    }
    case WM_MOUSEWHEEL:{
        wheelRemainder+=GET_WHEEL_DELTA_WPARAM(wp);
        const int notches=wheelRemainder/WHEEL_DELTA;wheelRemainder%=WHEEL_DELTA;
        if(notches)scale(hwnd,std::pow(1.25,notches));
        return 0;
    }
    case WM_COMMAND:
        switch(LOWORD(wp)){
#ifdef CPV_EMBEDDED_GRAPHICS
        case CmdZoomMenu:toggleZoomPopup(hwnd);return 0;
        case CmdToggleFit:if(image.width){if(zoom>0)resetView();else{zoom=1;pan={};}invalidateView(hwnd);}break;
#endif
        case About:if(!cpv::show_about(hwnd))MessageBoxW(hwnd,L"Unable to open About.",app,MB_OK|MB_ICONWARNING);break;
        case Open:choose(hwnd);break;
        case Previous:navigate(hwnd,-1);break;
        case Next:navigate(hwnd,1);break;
        case Fit:resetView();invalidateView(hwnd);break;
        case Actual:if(image.width){zoom=1;pan={};invalidateView(hwnd);}break;
        case Full:setFull(hwnd,!full);break;
        case CmdExitFullscreen:stopSlide(hwnd);setFull(hwnd,false);break;
        case Slide:if(slideshow){stopSlide(hwnd);setFull(hwnd,false);}else startSlide(hwnd);break;
        case ZoomIn:scale(hwnd,1.25);break;
        case ZoomOut:scale(hwnd,0.8);break;
        case Rotate:rotate(hwnd,true);break;
        case RotateBack:rotate(hwnd,false);break;
        default:return DefWindowProcW(hwnd,msg,wp,lp);
        }
#ifdef CPV_EMBEDDED_GRAPHICS
        refreshButtons();
#endif
        SetFocus(hwnd);return 0;
    case WM_ERASEBKGND:return 1; // WM_PAINT supplies the complete background and image together.
    case WM_PAINT: {
        PAINTSTRUCT ps{};HDC dc=BeginPaint(hwnd,&ps);
        if(dc&&!paintBuffered(hwnd,dc,ps.rcPaint))paintClient(hwnd,dc);
        EndPaint(hwnd,&ps);return 0;
    }
    case WM_PRINTCLIENT:paintClient(hwnd,reinterpret_cast<HDC>(wp));return 0;
    case WM_DESTROY:
#ifdef CPV_EMBEDDED_GRAPHICS
        closeZoomPopup();
        if(tooltipWindow){DestroyWindow(tooltipWindow);tooltipWindow=nullptr;}
#endif
        clientBackBuffer.reset();resetAlphaDisplay();clearAnimation(hwnd);stopSlide(hwnd);if(savedMenu&&savedMenu!=GetMenu(hwnd))DestroyMenu(savedMenu);PostQuitMessage(0);return 0;
    default:return DefWindowProcW(hwnd,msg,wp,lp);
    }
}
}
int WINAPI wWinMain(HINSTANCE inst,HINSTANCE,PWSTR,int show) {
#ifdef CPV_EMBEDDED_GRAPHICS
    int checkCount=0;auto checkArgs=CommandLineToArgvW(GetCommandLineW(),&checkCount);
    if(!checkArgs)return 20;
    const bool verify=checkCount==2&&lstrcmpW(checkArgs[1],L"--verify-graphics")==0;
    LocalFree(checkArgs);
    if(verify){
        try{
            if(cpv::embedded_graphics_count()!=119)return 21;
            for(std::size_t i=0;i<cpv::embedded_graphics_count();++i){
                auto decoded=cpv::embedded_graphics_image(i);
                if(!decoded.width||!decoded.height||decoded.pixels.size()!=std::size_t(decoded.width)*decoded.height*4)return 22;
            }
            for(const auto& group:{art::standard,art::large})for(auto spec:group){
                const auto& source=getSheet(spec);
                for(unsigned state=0;state<4;++state){
                    auto f=art::frame(source,spec,static_cast<art::State>(state));
                    if(f.width!=spec.width||f.height!=spec.height)return 24;
                }
            }
            for(bool largeDpi:{false,true}){
                const auto l=art::panel_layout(largeDpi);
                auto background=panelBackground(largeDpi,RGB(240,240,240));
                if(background.width!=l.width||background.height!=l.height)return 25;
                const auto& specs=largeDpi?art::large:art::standard;
                constexpr unsigned controls[]={0,1,3,4,5,6,7};
                for(unsigned i=0;i<7;++i)for(unsigned state=0;state<4;++state){
                    auto f=art::frame(getSheet(specs[controls[i]]),specs[controls[i]],static_cast<art::State>(state));
                    auto panel=background;art::blend_at(panel,f,l.buttons[i].x,l.buttons[i].y);
                    if(panel.pixels.size()!=background.pixels.size())return 26;
                }
            }
            return 0;
        }catch(...){return 23;}
    }
#endif
    SetProcessDPIAware();
#ifdef CPV_EMBEDDED_GRAPHICS
    INITCOMMONCONTROLSEX icc{sizeof(icc),ICC_WIN95_CLASSES};
    if(!InitCommonControlsEx(&icc))return 5;
#endif
    WNDCLASSW wc{};wc.lpfnWndProc=proc;wc.hInstance=inst;wc.lpszClassName=L"CPVNativeWindow";wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);
    #ifdef CPV_HAS_ORIGINAL_ICON
    wc.hIcon=LoadIconW(inst,MAKEINTRESOURCEW(101));
    if(!wc.hIcon)return 4;
#else
    wc.hIcon=LoadIconW(nullptr,IDI_APPLICATION);
#endif
    wc.hbrBackground=nullptr; // no separate window-class background erase
    if(!RegisterClassW(&wc)) return 1;
    HWND hwnd=CreateWindowW(wc.lpszClassName,app,WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN,CW_USEDEFAULT,CW_USEDEFAULT,900,650,nullptr,nullptr,inst,nullptr);
    if(!hwnd){
        return 2;
    }
#ifdef CPV_EMBEDDED_GRAPHICS
    // Never make the main window dependent on an optional popup.
    // CI still requires all seven tool registrations to succeed.
    if(!createTooltips(hwnd))OutputDebugStringW(L"CPV: tooltip initialization failed; main viewer remains available.\n");
#endif
    ShowWindow(hwnd,show);
    int count=0; auto args=CommandLineToArgvW(GetCommandLineW(),&count);
    if(args){
#ifdef CPV_EMBEDDED_GRAPHICS
        if(count==2&&lstrcmpW(args[1],L"--graphics-preview")==0)showGraphic(hwnd,0);else
#endif
        if(count>1)load(hwnd,args[1]);
        LocalFree(args);
    }
    HACCEL acc=createViewerAccelerators();
    MSG msg{};int result;
    while((result=GetMessageW(&msg,nullptr,0,0))>0) {
#ifdef CPV_EMBEDDED_GRAPHICS
        const bool zoomInput=zoomPopup&&(msg.hwnd==zoomPopup||IsChild(zoomPopup,msg.hwnd));
#else
        const bool zoomInput=false;
#endif
        if(zoomInput||!TranslateAcceleratorW(hwnd,acc,&msg)){TranslateMessage(&msg);DispatchMessageW(&msg);}
    }
    if(acc) DestroyAcceleratorTable(acc);
    return result<0?3:static_cast<int>(msg.wParam);
}
