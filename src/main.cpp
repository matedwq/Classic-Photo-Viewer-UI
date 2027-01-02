#include "viewer_playback.hpp"
#include <chrono>
#include "scene.hpp"
#include "raster_detail.hpp"
#include "heif_detail.hpp"
#include "scientific_pair.hpp"
#include "pixel_ops.hpp"
#include "avif_playback.hpp"
#include "heif_playback.hpp"
#include "jxr.hpp"
#include "svg.hpp"
#include "avif_raster.hpp"
#include "jxl.hpp"
#include "j2k.hpp"
#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <commdlg.h>
#ifdef CPV_EMBEDDED_GRAPHICS
#include <commctrl.h>
#include <map>
#include "toolbar_art.hpp"
#include "controls.hpp"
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
#ifdef CPV_VISUAL_PROBE
int checkViewerWindowIcons(HWND);
#include <shlobj.h> // DROPFILES, used only to construct the diagnostic HDROP.
#include <array>
#include <iterator>
#include <map>
#endif
#include "bmp.hpp"
#include "image_decode.hpp"
#include "tiff.hpp"
#include "file_snapshot_win.hpp"
#include "camera_raw.hpp"
#include "cr2.hpp"
#include "dng.hpp"
#include "jpeg.hpp"
#include "extra_formats.hpp"
#include "png.hpp"
#include "apng_playback.hpp"
#include "gif_playback.hpp"
#include "webp_playback.hpp"
#include <variant>
#include "version.hpp"
#include "about_dialog.hpp"
#include "update_dialog.hpp"
#include "install_cleanup.hpp"
#include "format_registry.hpp"
#include "windows_folder.hpp"
#include "file_dialog_groups.hpp"
#include <memory>
#include <mutex>
#include <utility>
#include "read_only_input.hpp"
#include "zoom_model.hpp"
#include "inspection_dialog.hpp"
#include "professional.hpp"
#include "hdr_window.hpp"

namespace cpv::bench {bool show(HWND owner);}

namespace {
constexpr wchar_t app[] = L"Classic Photo Viewer UI";
constexpr int Open=101, Previous=102, Next=103, Fit=104, ZoomIn=105, ZoomOut=106, Rotate=107, RotateBack=108, Slide=109, Full=110, Actual=111, CmdExitFullscreen=112, CmdZoomMenu=113, CmdToggleFit=114, About=115, CmdChecksums=116, CmdProperties=117, Update=118, Benchmark=119, CmdDiagnostic=120;
HACCEL createViewerAccelerators(){
    ACCEL keys[]={{FVIRTKEY|FCONTROL,'O',Open},{FVIRTKEY,VK_LEFT,Previous},{FVIRTKEY,VK_RIGHT,Next},{FVIRTKEY,VK_ADD,ZoomIn},{FVIRTKEY,VK_SUBTRACT,ZoomOut},{FVIRTKEY,'0',Fit},{FVIRTKEY,'1',Actual},{FVIRTKEY,VK_F5,Slide},{FVIRTKEY,VK_F9,Benchmark},{FVIRTKEY,VK_F11,Full},{FVIRTKEY,VK_ESCAPE,CmdExitFullscreen}};
    return CreateAcceleratorTableW(keys,static_cast<int>(sizeof(keys)/sizeof(keys[0])));
}
cpv::Image image;
bool imageHasAlpha=false;
bool openError=false, noDicomPixels=false;
bool gifDetailsOnly=false;
bool paintingStartup=false;
std::wstring failedPath;
std::vector<std::uint8_t> alphaDisplay;
bool alphaDisplayFull=false;
void resetAlphaDisplay() noexcept{std::vector<std::uint8_t>().swap(alphaDisplay);}
std::wstring current;
std::optional<cpv::FileSnapshot> currentSnapshot;
cpv::viewport::Queue detailQueue;
std::uint64_t detailEpoch = 0;
bool detailActive = false;
void resetDetail() {
    ++detailEpoch;
    detailQueue.clear();
    detailActive = false;
}
struct TiffDocument {
    cpv::viewport::PageHistory history;
    std::vector<cpv::TiffPage> pages;
    std::optional<cpv::FlatRaster> flat;
    std::shared_ptr<const cpv::PhotoDetail> photoSource;
    std::unique_ptr<cpv::ScenePlayback> book;
    std::string_view photoType;
    std::size_t count() const { return book ? book->pages() : pages.size(); }
    std::size_t index{};
    unsigned width{}, height{}, turns{}, channel{};
    std::shared_ptr<cpv::SvgPage> vector;
    std::shared_ptr<const cpv::Image> scan;
    void retainScan(cpv::Image &raster) {
        // DjVu masks and IW44 backgrounds are decoded once at native
        // resolution. Keep a compact overview for immediate wheel feedback.
        const auto w = raster.width, h = raster.height;
        if (std::max(w, h) <= 2048)
            return;
        unsigned stride = (std::max(w, h) + 2047) / 2048;
        unsigned cols = (w + stride - 1) / stride, rows = (h + stride - 1) / stride;
        cpv::Image overview{cols, rows, std::vector<std::uint8_t>(4ull * cols * rows, 255)};
        for (unsigned y = 0; y < rows; ++y)
            for (unsigned x = 0; x < cols; ++x) {
                unsigned sum[3]{}, n = 0;
                for (unsigned j = y * stride; j < std::min(h, (y + 1) * stride); ++j)
                    for (unsigned i = x * stride; i < std::min(w, (x + 1) * stride); ++i) {
                        auto p = raster.pixels.data() + 4ull * (j * w + i);
                        for (unsigned k = 0; k < 3; ++k)
                            sum[k] += p[k];
                        ++n;
                    }
                for (unsigned k = 0; k < 3; ++k)
                    overview.pixels[4ull * (y * cols + x) + k] = std::uint8_t((sum[k] + n / 2) / n);
            }
        scan = std::make_shared<cpv::Image>(std::move(raster));
        width = w;
        height = h;
        raster = std::move(overview);
    }
    bool reduced() const {return width&&(width!=image.width||height!=image.height);}
    void select(std::size_t page){
        index=page;turns=0;
        auto main=pages.at(index).full;
        width=main.orientation>=5?main.height:main.width;
        height=main.orientation>=5?main.width:main.height;
    }
    std::wstring label() const {
        if(!photoType.empty()){
            std::wstring name(photoType.begin(),photoType.end());
            if(!book)return L" ["+name+L"]";
            return L" ["+name+L" "+std::to_wstring(index+1)+L"/"+std::to_wstring(count())+L"  PgUp/PgDn]";
        }
        if(book&&book->levels()){
            constexpr const wchar_t* names[]={L"RGBA",L"R",L"G",L"B",L"A"};
            auto m=book->levels();
            return L" [Surface "+std::to_wstring(1+index/m)+L"/"+std::to_wstring(count()/m)+
                L", mip "+std::to_wstring(index%m)+L", "+names[channel]+L"  Ctrl+0-4]";
        }
        if(book)return L" [Page "+std::to_wstring(index+1)+L"/"+std::to_wstring(count())+L"  PgUp/PgDn]"+(book->preview()?L" [Document preview]":L"");
        if(pages.empty())return {};
        std::wstring text;
        if(pages.size()>1)text=L" [Page "+std::to_wstring(index+1)+L"/"+std::to_wstring(pages.size())+L"  PgUp/PgDn]";
        if(auto code=pages[index].epsg)text+=L" [EPSG "+std::to_wstring(code)+L"]";
        return text;
    }
};
TiffDocument document;
unsigned viewWidth(){return document.width?document.width:image.width;}
unsigned viewHeight(){return document.height?document.height:image.height;}
struct TiffFile {
    std::stop_token stop;
    std::mutex positionLock;
    cpv::detail::ReadHandle handle;
    cpv::FileSnapshot snapshot;
    explicit TiffFile(const std::filesystem::path& path):handle(path),snapshot(cpv::detail::file_snapshot(handle.value)){}
    static void read(void* p,std::uint64_t offset,std::span<std::uint8_t> bytes){
        const std::lock_guard lock(static_cast<TiffFile*>(p)->positionLock);
        if(static_cast<TiffFile*>(p)->stop.stop_requested())throw std::runtime_error("Cancelled");
        auto h=static_cast<TiffFile*>(p)->handle.value;
        LARGE_INTEGER position{};position.QuadPart=static_cast<LONGLONG>(offset);
        DWORD n=0;
        if(!SetFilePointerEx(h,position,nullptr,FILE_BEGIN)||
           !ReadFile(h,bytes.data(),static_cast<DWORD>(bytes.size()),&n,nullptr)||n!=bytes.size())
            throw std::runtime_error("TIFF read");
    }
    cpv::TiffInput input(){cpv::TiffInput src(snapshot.size,this,read);src.concurrent=true;return src;}
    void verify(const std::filesystem::path& path,const cpv::FileSnapshot& expected) const {
        if(snapshot!=expected||cpv::detail::file_snapshot(handle.value)!=expected||!cpv::detail::path_matches(path,expected))
            throw std::runtime_error("TIFF changed");
    }
};
unsigned originalDisplayWidth=0,originalDisplayHeight=0;
bool inspectionActive=false;
bool hasTransparency(const cpv::Image& im){
    return cpv::has_transparency(im);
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
HMONITOR savedMonitor{};
RECT savedWork{};
int savedDpi=96;
const char* fullStage="not started";
DWORD fullError=0;
UINT_PTR slideTimer=0;
constexpr UINT slideIntervalMs=3000;
UINT_PTR nextSlideTimer=100; // shared monotonically increasing timer IDs
UINT_PTR animationTimer=0;
using AnimationClock=std::chrono::steady_clock;
std::chrono::time_point<AnimationClock,std::chrono::nanoseconds> animationDeadline{};
bool animationSuspended=false;
// The native animation codecs expose the same playback operations. Keep a single
// timer/rotation lifecycle, without changing either codec's loop semantics.
using cpv::ViewerPlayback;
std::unique_ptr<ViewerPlayback> animation;
unsigned animationTurns=0;
// Immutable replacement frames stay owned by the active player. Painting
// and rotation are synchronous on the UI thread. No borrowed pointer is
// retained across an advance or a file change.
const std::vector<std::uint8_t>& displayPixels() noexcept{
    if(animation&&image.pixels.empty()&&animation->immutable_frame())
        return animation->image().pixels;
    return image.pixels;
}
cpv::Image initialFrame(const ViewerPlayback& player,bool single){
    const auto& frame=player.image();
    if(!single&&player.immutable_frame())return {frame.width,frame.height,{}};
    return frame;
}
cpv::zoom_model::Point pan{};
POINT lastMouse{};
int dpi=96;
cpv::ui::Icons viewerIcons;
int wheelRemainder=0,photoWheelRemainder=0;
double fit(HWND hwnd);
void clampPan(HWND hwnd);
void setZoom(HWND hwnd,double target,std::optional<cpv::zoom_model::Point> cursor={});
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
cpv::controls::Panel preparedPanel;
int artPx(unsigned n){return std::max(1,MulDiv(static_cast<int>(n),dpi,dpi>=120?120:96));}
art::PanelLayout panelLayout(){return art::panel_layout(dpi>=120);}
RECT panelRect(HWND hwnd){
    RECT r{};GetClientRect(hwnd,&r);const auto l=panelLayout();
    int w=std::min<int>(r.right,artPx(l.width)),h=artPx(l.height);
    int x=(r.right-w)/2,y=std::max(0L,r.bottom-px(33)-h/2);
    return {x,y,x+w,y+h};
}
void blitPanel(HDC dc,const cpv::Image& pixels,RECT target){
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
        const int id=GetDlgCtrlID(b);
        const bool enabled=image.width!=0 || ((document.book||gifDetailsOnly||(openError&&!failedPath.empty()))&&(id==Previous||id==Next));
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
                setZoom(owner,cpv::zoom_model::from_position(pos,fit(owner)));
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
bool drawPrepared(const DRAWITEMSTRUCT& d){
    if(!preparedPanel.sourceDpi)return false;
    const auto id=controlFor(static_cast<int>(d.CtlID));
    const auto state=(d.itemState&ODS_DISABLED)?art::State::disabled:
        (d.itemState&ODS_SELECTED)?art::State::pressed:
        hotButton==d.hwndItem?art::State::hover:art::State::normal;
    const auto saved=SaveDC(d.hDC);
    if(!saved)return false;
    auto r=d.rcItem;
    blitPanel(d.hDC,preparedPanel.button(id,state),r);
    if(d.itemState&ODS_FOCUS){InflateRect(&r,-2,-2);DrawFocusRect(d.hDC,&r);}
    RestoreDC(d.hDC,saved);
    return true;
}
#endif
RECT viewRect(HWND hwnd){RECT r{};GetClientRect(hwnd,&r);if(!full)r.bottom=std::max(0L,r.bottom-px(66));return r;}
void invalidateView(HWND hwnd){const RECT view=viewRect(hwnd);InvalidateRect(hwnd,&view,FALSE);}
void resetView(){zoom=0;pan={};wheelRemainder=photoWheelRemainder=0;}
void layout(HWND hwnd){
    RECT r{};GetClientRect(hwnd,&r);
#ifdef CPV_EMBEDDED_GRAPHICS
    if(!full){
        try{preparedPanel.prepare(dpi,GetSysColor(COLOR_BTNFACE));}
        catch(...){preparedPanel={};OutputDebugStringW(L"Toolbar preparation failed.\\n");}
    }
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
    stopAnimationTimer(hwnd);animationSuspended=false;animation.reset();animationTurns=0;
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
// Only one frame can be pending. Accumulate the intended presentation
// times, including decode time, but never replay a backlog after a stall.
void animationVisibility(HWND hwnd,bool minimized){
    if(!animation||animation->finished())return;
    if(minimized){
        if(animationTimer){stopAnimationTimer(hwnd);animationSuspended=true;}
    }else if(animationSuspended){
        animationSuspended=false;
        animationDeadline=AnimationClock::now()+std::chrono::nanoseconds(animation->presentation_ns());
        animationTimer=newViewerTimer(hwnd,animation->delay_ms());
    }
}
void advanceAnimation(HWND hwnd){
    if(IsIconic(hwnd)){animationVisibility(hwnd,true);return;}
    stopAnimationTimer(hwnd);
    if(!animation)return;
    try{
        if(!animation->advance())return;
        const bool changed=!animation->unchanged();
        if(changed){
            const auto& frame=animation->image();
            if(animationTurns)image=oriented(frame,animationTurns);
            else if(animation->immutable_frame())image={frame.width,frame.height,{}};
            else{
                // Keep a snapshot when the next decode may mutate its canvas.
                image.pixels=frame.pixels;
                image.width=frame.width;image.height=frame.height;
            }
            imageHasAlpha=hasTransparency(frame);
            if(!imageHasAlpha||alphaDisplay.capacity()>(16u<<20))resetAlphaDisplay();
            else alphaDisplay.clear();
        }
        using namespace std::chrono;
        const auto now=AnimationClock::now();
        animationDeadline=cpv::frame_deadline(animationDeadline,now,nanoseconds(animation->presentation_ns()));
        const auto wait=ceil<milliseconds>(animationDeadline-now).count();
        animationTimer=newViewerTimer(hwnd,wait>10?UINT(wait):10u);
        if(changed)invalidateView(hwnd);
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
        auto monitor=MonitorFromWindow(hwnd,MONITOR_DEFAULTTONEAREST);
        MONITORINFO info{sizeof(info)};
        if(savedMonitor && (monitor!=savedMonitor || dpi!=savedDpi) && GetMonitorInfoW(monitor,&info)){
            const auto work=info.rcWork;
            auto& r=savedPlacement.rcNormalPosition;
            const int w=std::min<int>(work.right-work.left,MulDiv(r.right-r.left,dpi,savedDpi));
            const int h=std::min<int>(work.bottom-work.top,MulDiv(r.bottom-r.top,dpi,savedDpi));
            const auto left=std::clamp<LONG>(info.rcMonitor.left+MulDiv(r.left-savedWork.left,dpi,savedDpi),
                info.rcMonitor.left,info.rcMonitor.left+work.right-work.left-w);
            const auto top=std::clamp<LONG>(info.rcMonitor.top+MulDiv(r.top-savedWork.top,dpi,savedDpi),
                info.rcMonitor.top,info.rcMonitor.top+work.bottom-work.top-h);
            r={left,top,left+w,top+h};
        }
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
        savedMonitor=MonitorFromWindow(hwnd,MONITOR_DEFAULTTONEAREST);savedDpi=dpi;savedWork=mi.rcMonitor;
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
        auto next=cpv::controls::preview(index);
        auto title=L"Vector graphics preview #"+std::to_wstring(index)+L" ("+std::to_wstring(next.width)+L"x"+std::to_wstring(next.height)+L") - "+app;
        clearAnimation(hwnd);resetAlphaDisplay();imageHasAlpha=hasTransparency(next);image=std::move(next);openError=false;gifDetailsOnly=false;failedPath.clear();resetDetail();document={};graphicsPreview=true;graphicIndex=index;current.clear();currentSnapshot.reset();resetView();
        SetWindowTextW(hwnd,title.c_str());refreshButtons();InvalidateRect(hwnd,nullptr,FALSE);return true;
    }catch(...){MessageBoxW(hwnd,L"Cannot decode embedded graphic.",app,MB_OK|MB_ICONWARNING);return false;}
}
#endif
constexpr unsigned HdrReset = 3000, HdrDarker = 3001, HdrBrighter = 3002, HdrShoulder = 3003,
                   HdrOutput = 3004, HdrLayers = 3100;
struct HdrState {
    bool enabled = false;
    int exposure = 0;
    bool shoulder = false;
    unsigned layer = 0;
    std::vector<std::string> labels;
    std::wstring label(unsigned n) const {
        std::wstring out = std::to_wstring(n + 1) + L". ";
        for (unsigned char c : labels[n]) {
            if (c == '&')
                out += L'&';
            out += c >= 32 && c < 127 ? wchar_t(c) : L'_';
        }
        return out;
    }
};
HdrState hdrView;
void refreshHDR(HWND hwnd) {
    HMENU parent = GetSubMenu(savedMenu ? savedMenu : GetMenu(hwnd), 1);
    if (!parent)
        return;
    if (GetMenuItemCount(parent) > 4)
        DeleteMenu(parent, 4, MF_BYPOSITION);
    if (!hdrView.enabled)
        return;
    auto menu = CreatePopupMenu();
    if (!menu)
        return;
    AppendMenuW(menu, MF_STRING, HdrOutput, L"Show on HDR display (Esc to close)");
    AppendMenuW(menu, MF_STRING | (hdrView.shoulder ? MF_CHECKED : 0), HdrShoulder,
                L"Compress SDR highlights");
    AppendMenuW(menu, MF_STRING | (hdrView.exposure <= -8 ? MF_GRAYED : 0), HdrDarker,
                L"Decrease exposure by 1 EV");
    AppendMenuW(menu, MF_STRING | (hdrView.exposure >= 8 ? MF_GRAYED : 0), HdrBrighter,
                L"Increase exposure by 1 EV");
    AppendMenuW(menu, MF_STRING, HdrReset, L"Reset exposure and mapping");
    if (hdrView.labels.size() > 1) {
        HMENU layers = CreatePopupMenu();
        for (unsigned i = 0; i < hdrView.labels.size(); ++i)
            AppendMenuW(layers, MF_STRING | (i == hdrView.layer ? MF_CHECKED : 0), HdrLayers + i,
                        hdrView.label(i).c_str());
        AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(layers), L"EXR part or layer");
    }
    if (!AppendMenuW(parent, MF_POPUP, reinterpret_cast<UINT_PTR>(menu), L"HDR and layers"))
        DestroyMenu(menu);
}
void changeHDR(HWND hwnd, unsigned command) {
    if (!hdrView.enabled || current.empty() || !currentSnapshot)
        return;
    try {
        auto settings = hdrView;
        if (command >= HdrLayers)
            settings.layer = command - HdrLayers;
        else if (command == HdrReset) {
            settings.shoulder = false;
            settings.exposure = 0;
        } else if (command == HdrShoulder)
            settings.shoulder = !settings.shoulder;
        else if (command == HdrDarker || command == HdrBrighter)
            settings.exposure = std::clamp(settings.exposure + (command == HdrDarker ? -1 : 1), -8, 8);
        cpv::FileSnapshot snap;
        auto data = cpv::read_image_bytes(std::filesystem::path(current), cpv::image_input_limit, &snap);
        if (snap != *currentSnapshot)
            throw std::runtime_error("Image changed");
        std::vector<float> linear;
        auto frame = cpv::decode_hdr(data, {settings.layer, std::ldexp(1.f, settings.exposure),
                                            settings.shoulder, command == HdrOutput ? &linear : nullptr,
                                            command == HdrOutput ? cpv::hdr_window::headroom(hwnd) : 0.f});
        if (command == HdrOutput) {
            stopSlide(hwnd);
            if (!cpv::hdr_window::show(hwnd, frame.width, frame.height, linear))
                MessageBoxW(hwnd, L"HDR output is unavailable. Check Windows HDR settings for this display.",
                            app, MB_OK | MB_ICONINFORMATION);
            return;
        }
        auto title = std::filesystem::path(current).filename().wstring();
        if (settings.labels.size() > 1)
            title += L" [" + settings.label(settings.layer) + L"]";
        if (settings.exposure)
            title += L" [" + std::to_wstring(settings.exposure) + L" EV]";
        if (settings.shoulder)
            title += L" [SDR highlights]";
        title += L" - ";
        title += app;
        if (settings.layer != hdrView.layer || image.width != frame.width || image.height != frame.height)
            resetView();
        hdrView = std::move(settings);
        resetAlphaDisplay();
        imageHasAlpha = hasTransparency(frame);
        image = std::move(frame);
        originalDisplayWidth = viewWidth();
        originalDisplayHeight = viewHeight();
        refreshHDR(hwnd);
        SetWindowTextW(hwnd, title.c_str());
        invalidateView(hwnd);
    } catch (const std::exception &) {
        MessageBoxW(hwnd,
                    L"Cannot render this layer or HDR surface. The image may have changed or exceeded the "
                    L"display budget.",
                    app, MB_OK | MB_ICONWARNING);
    }
}
bool load(HWND hwnd, const std::wstring &path, bool quiet = false, bool manualNavigation = false) {
    cpv::prefetch_adjacent({});
    try {
        auto absolutePath=std::filesystem::absolute(path).wstring();
        cpv::FileSnapshot nextSnapshot;
        std::unique_ptr<ViewerPlayback> pending;
        cpv::Image next;
        TiffDocument nextDocument;
        bool partialTiff=false;
        HdrState nextHdr;
        const auto extension=std::filesystem::path(absolutePath).extension().wstring();
        if(_wcsicmp(extension.c_str(),L".arq")==0){
            TiffFile file(absolutePath);
            next=cpv::decode_sony_arq(file.input());
            file.verify(absolutePath,file.snapshot);
            nextSnapshot=file.snapshot;
        }
        if(_wcsicmp(extension.c_str(),L".nd2")==0||_wcsicmp(extension.c_str(),L".lif")==0){
            auto file=std::make_shared<TiffFile>(absolutePath);
            if(auto stack=cpv::ScenePlayback::microscopy(file->input(),file)){
                file->verify(absolutePath,file->snapshot);
                nextSnapshot=file->snapshot;
                next=stack->take_still();
                nextDocument.index=stack->index();
                if(stack->pages()>1)nextDocument.book=std::move(stack);
            }
        }
        for(auto ext:{L".bmp",L".ppm",L".pgm",L".pnm"}){
            if(_wcsicmp(extension.c_str(),ext)!=0)continue;
            TiffFile file(absolutePath);
            if(file.snapshot.size>16ull*1024*1024){
                auto flat=cpv::flat_probe(file.input());
                if(flat&&(flat->large()||file.snapshot.size>cpv::image_input_limit)){
                    next=cpv::flat_region(file.input(),*flat,flat->initial());
                    file.verify(absolutePath,file.snapshot);
                    nextSnapshot=file.snapshot;
                    if(flat->needs_overview()){
                        nextDocument.flat=flat;
                        nextDocument.width=flat->width;nextDocument.height=flat->height;
                    }
                }
            }
            break;
        }
        for(auto ext:{L".tif",L".tiff",L".btf",L".tf8",L".bigtiff",L".svs",L".lsm",L".geotiff",L".geotif"}){
            if(_wcsicmp(extension.c_str(),ext)!=0)continue;
            TiffFile file(absolutePath);
            try{
                std::array<std::uint8_t,16> header{};
                TiffFile::read(&file,0,header);
                if(cpv::has_cr2_signature(header)||!cpv::camera_signature(header).empty())break;
                nextDocument.pages=cpv::tiff_pages(file.input());
                nextDocument.select(0);
                try{next=cpv::tiff_overview(file.input(),nextDocument.pages.front());}
                catch(const std::runtime_error&){
                    next=cpv::recover_tiff_rows(file.input(),nextDocument.pages.front().full.offset);
                    nextDocument.width=next.width;nextDocument.height=next.height;
                    partialTiff=true;
                }
                nextSnapshot=file.snapshot;
                file.verify(absolutePath,nextSnapshot);
            }catch(const std::runtime_error&){
                // Misnamed files and TIFF-based camera formats use normal signature dispatch.
                nextDocument={};next={};partialTiff=false;
            }
            break;
        }
        bool savedComposite=false,partialJp2=false,partialBmp=false,documentPreview=false,reducedJpeg=false,partialJpeg=false,partialPng=false,embeddedPng=false,cameraPreview=false;
        bool heifBase=false,heifPoster=false,apngPoster=false,jxrPreview=false,basePreview=false,partialAvif=false,poster=false,partialGif=false,partialWebp=false,detailsOnly=false;
        if(!next.width){
            auto data=cpv::read_image_bytes(std::filesystem::path(absolutePath),cpv::science::xisf_limit,&nextSnapshot);
            cpv::science::resolve_pair(absolutePath,data,[](const auto& path){return cpv::read_image_bytes(path,cpv::image_input_limit);});
            const auto avif=cpv::avif_kind(data);
            if(cpv::alternative_raster(data)){
                next=cpv::decode_extra(data);
            }else if(cpv::has_j2k_signature(data)){
                next=cpv::decode_j2k(data,0,&partialJp2);
            }else if(data.size()>=6&&data[0]=='B'&&data[1]=='P'&&data[2]=='G'&&data[3]==0xfb&&!(data[5]&1)){
                next=cpv::decode_extra(data);
                poster=(data[5]&1)!=0;
            }else if((!quiet||manualNavigation)&&data.size()>=2&&data[0]==255&&data[1]==216&&cpv::camera_signature(data).empty()){
                auto preview=cpv::open_jpeg_view(data,nextDocument.photoSource);
                if(nextDocument.photoSource){
                    nextDocument.width=nextDocument.photoSource->width;
                    nextDocument.height=nextDocument.photoSource->height;
                }
                next=std::move(preview.image);partialJpeg=preview.partial;
                reducedJpeg=preview.reduction!=1;
                nextHdr.enabled=!partialJpeg&&!reducedJpeg&&cpv::hdr_signature(data);
            }else if(cpv::jxr_signature(data)){
                cpv::read_jxr(data,&next,&jxrPreview);
                nextHdr.enabled=!jxrPreview&&cpv::jxr_hdr(data);
            }else if(cpv::scene_signature(data)){
                const bool animatedBpg=data.size()>=6&&data[0]=='B'&&data[1]=='P'&&data[2]=='G'&&data[3]==0xfb;
                cpv::ScenePlayback scene(std::move(data));
                poster=scene.preview()&&animatedBpg;
                savedComposite=scene.saved_composite();
                documentPreview=!poster&&scene.preview()&&scene.pages()==1;
                if(!scene.finished())pending=std::make_unique<ViewerPlayback>(std::move(scene));
                if(pending)next=pending->image();else {
                    next=scene.take_still();
                    nextDocument.index=scene.index();
                    nextDocument.vector=scene.take_page();
                    if(scene.scan())nextDocument.retainScan(next);
                    if(scene.pages()>1||scene.levels())nextDocument.book=std::make_unique<cpv::ScenePlayback>(std::move(scene));
                }
            }else if(cpv::has_svg_signature(data)){
                bool active=false;cpv::SvgAssets assets;
                cpv::read_svg(data,&next,0,0,&active,&assets);
                if(active){
                    pending=std::make_unique<ViewerPlayback>(cpv::SvgPlayback(data,std::move(next),std::move(assets)));
                    next=pending->image();
                }else{
                    nextDocument.vector=std::make_shared<cpv::SvgPage>();
                    nextDocument.vector->markup.assign(reinterpret_cast<const char*>(data.data()),data.size());
                }
            }else if(avif==cpv::AvifKind::sequence){
                try{pending=std::make_unique<ViewerPlayback>(cpv::AvifPlayback(std::move(data)));}
                catch(const std::runtime_error&){poster=true;}
                next=pending?pending->image():cpv::decode_for_viewer(data,cameraPreview,&heifBase);
            }else if(avif==cpv::AvifKind::still){
                cpv::FlatRaster source{};
                next=cpv::decode_avif_for_display(data,&basePreview,3,&source,&partialAvif);
                if(source.gray){
                    nextDocument.width=source.width;nextDocument.height=source.height;
                    nextDocument.flat=std::move(source);
                }
            }else if(cpv::heif_timed(data)){
                try{pending=std::make_unique<ViewerPlayback>(cpv::HeifPlayback(std::move(data)));}
                catch(const std::runtime_error&){heifPoster=true;}
                next=pending?pending->image():cpv::decode_for_viewer(data,cameraPreview,&heifBase);
            }else if(cpv::has_jxl_signature(data)){
                cpv::JxlPlayback j(std::move(data),false,true);
                if(j.finished())next=j.release_image();
                else {pending=std::make_unique<ViewerPlayback>(std::move(j));next=pending->image();}
            }else if(cpv::has_apng_control(data)){
                try{
                    auto animation=cpv::prepare_apng_viewer(data,partialPng);
                    const bool single=animation.frames.size()==1;
                    pending=std::make_unique<ViewerPlayback>(std::move(animation));
                    next=initialFrame(*pending,single);
                    if(single)pending.reset();
                }
                catch(const std::runtime_error&){pending.reset();partialPng=false;next=cpv::decode_apng_default(data);apngPoster=true;}
            }else if(cpv::has_png_signature(data)){
                auto png=cpv::open_png_view(data,nextDocument.photoSource);
                if(nextDocument.photoSource){
                    nextDocument.width=nextDocument.photoSource->width;
                    nextDocument.height=nextDocument.photoSource->height;
                }
                next=std::move(png.image);partialPng=png.partial;embeddedPng=png.embedded;
                nextHdr.enabled=!partialPng&&!embeddedPng&&!nextDocument.photoSource&&cpv::hdr_signature(data);
            }else if(cpv::has_gif_signature(data)){
                try{
                    auto gif=cpv::prepare_gif_viewer(data,partialGif);
                    pending=std::make_unique<ViewerPlayback>(std::move(gif));next=initialFrame(*pending,pending->finished());
                    if(pending->finished())pending.reset();
                }catch(const std::runtime_error&){
                    // Explicit open keeps inspection and navigation available.
                    // Do not interrupt a slideshow with a metadata-only file.
                    if(quiet||data.size()<13)throw;
                    detailsOnly=true;
                }
            }else if(cpv::has_webp_signature(data)){
                const auto c=cpv::parse_webp_for_display(data,true);
                if(c.animated){
                    auto decoded=cpv::prepare_webp_viewer(std::move(data));
                    partialWebp=decoded.partial;
                    pending=std::make_unique<ViewerPlayback>(std::move(decoded));next=initialFrame(*pending,pending->finished());
                    if(pending->finished())pending.reset();
                }else next=cpv::decode_webp_still_for_display(data,c.frames.front(),partialWebp);
            }else if(cpv::hdr_signature(data)){
                nextHdr.enabled=true;
                if(data[0]==0x76)nextHdr.labels=cpv::exr_layers(data);
                if(data.size()>=12&&data[4]=='f'&&data[5]=='t')
                    next=cpv::decode_for_viewer(data,cameraPreview,&heifBase);
                else next=cpv::decode_hdr(data,{});
            }else {
                next=cpv::decode_for_viewer(data,cameraPreview,&heifBase,&partialBmp,&savedComposite);
                if(partialBmp&&!data.empty()&&(data[0]=='I'||data[0]=='M')){
                    partialTiff=true;partialBmp=false;
                }
            }
            if(heifBase&&!pending&&!nextDocument.book){
                if(auto source=cpv::heif_overview_detail(data,next)){
                    nextDocument.width=source->width;
                    nextDocument.height=source->height;
                    nextDocument.photoSource=std::move(source);
                }
            }
            if(!pending&&!nextDocument.book&&next.width&&!partialJpeg&&!partialPng&&!partialTiff&&!partialJp2&&!partialWebp&&!partialAvif&&!reducedJpeg&&!data.empty()){
                auto ext=std::filesystem::path(absolutePath).extension().wstring();
                if(ext.size()<24)
                    nextDocument.book=cpv::ScenePlayback::photo_views(data,next,std::string(ext.begin(),ext.end()),nextDocument.photoType);
            }
        }
        auto title=std::filesystem::path(absolutePath).filename().wstring()+nextDocument.label()+
            (apngPoster?L" [APNG poster] - ":jxrPreview?L" [JPEG XR partial preview] - ":heifBase?L" [HEIF base layer / preview] - ":partialAvif?L" [Partial AVIF] - ":basePreview?L" [AVIF base layer / overview] - ":heifPoster?L" [HEIF poster] - ":poster?L" [AVIF poster] - ":detailsOnly?L" [Damaged GIF] - ":partialGif?L" [Partial GIF] - ":partialWebp?L" [Partial WebP] - ":
             partialJp2?L" [Partial JPEG 2000] - ":partialTiff?L" [Partial TIFF] - ":partialBmp?L" [Partial BMP] - ":documentPreview?L" [Document preview] - ":savedComposite?L" [Saved composite] - ":partialJpeg?L" [Partial JPEG] - ":reducedJpeg?L" [JPEG overview] - ":embeddedPng?L" [Embedded PNG - original damaged] - ":partialPng?L" [Partial PNG] - ":cameraPreview?L" [Camera JPEG preview] - ":L" - ")+app;
        const bool transparent=hasTransparency(pending?pending->image():next);
        const auto timer=pending?newViewerTimer(hwnd,pending->delay_ms()):0;
        if(pending&&!timer)throw std::runtime_error("Animation timer");
        // No state changes until decoding, title, first frame and timer succeed.
        clearAnimation(hwnd);animation=std::move(pending);animationTimer=timer;
        if(animation){
            animationDeadline=AnimationClock::now()+std::chrono::nanoseconds(animation->presentation_ns());
            if(IsIconic(hwnd))animationVisibility(hwnd,true);
        }
        openError=false;failedPath.clear();gifDetailsOnly=detailsOnly;
        if(detailsOnly)stopSlide(hwnd);
        resetAlphaDisplay();image=std::move(next);imageHasAlpha=transparent;current=std::move(absolutePath);currentSnapshot=nextSnapshot;
        hdrView=std::move(nextHdr);refreshHDR(hwnd);
        resetDetail();document=std::move(nextDocument);originalDisplayWidth=viewWidth();originalDisplayHeight=viewHeight();resetView();
#ifdef CPV_EMBEDDED_GRAPHICS
        graphicsPreview=false;closeZoomPopup();
#endif
        SetWindowTextW(hwnd,title.c_str());
#ifdef CPV_EMBEDDED_GRAPHICS
        refreshButtons();
#endif
        if(!quiet&&!full&&IsWindowVisible(hwnd)&&!IsZoomed(hwnd))ShowWindow(hwnd,SW_MAXIMIZE);
        InvalidateRect(hwnd,nullptr,FALSE);return true;
    } catch (const std::exception &error) {
        if(!quiet){
            noDicomPixels=dynamic_cast<const cpv::science::NoDicomPixels*>(&error)!=nullptr;
            stopSlide(hwnd);clearAnimation(hwnd);cancelDrag(hwnd);resetAlphaDisplay();resetView();
            hdrView={};refreshHDR(hwnd);
            current.clear();currentSnapshot.reset();resetDetail();document={};image={};imageHasAlpha=false;
            originalDisplayWidth=originalDisplayHeight=0;openError=true;gifDetailsOnly=false;
            try{failedPath=path;}catch(...){failedPath.clear();}
#ifdef CPV_EMBEDDED_GRAPHICS
            graphicsPreview=false;closeZoomPopup();refreshButtons();
#endif
            SetWindowTextW(hwnd,app);
            InvalidateRect(hwnd,nullptr,FALSE);
        }
        return false;
    }
}
void choose(HWND hwnd) {
    wchar_t path[32768]{};
    OPENFILENAMEW o{}; o.lStructSize=sizeof(o); o.hwndOwner=hwnd;
    const auto patterns=cpv::registered_patterns();
    std::wstring filter=L"Supported images ("+patterns+L")";filter.push_back(L'\0');
    filter+=patterns;filter.push_back(L'\0');
    filter.append(cpv::file_dialog_groups,std::size(cpv::file_dialog_groups));
    o.lpstrFilter=filter.c_str();
    o.lpstrFile=path; o.nMaxFile=32768; o.Flags=OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR|OFN_DONTADDTORECENT;
    if(GetOpenFileNameW(&o)) load(hwnd,path);
}
using cpv::folder::supportedExtension;
cpv::folder::Index folderIndex;
bool navigate(HWND hwnd,int delta,bool quiet=false) {
    if(delta!=1&&delta!=-1)return false;
    #ifdef CPV_EMBEDDED_GRAPHICS
    if(graphicsPreview){
        const auto n=cpv::controls::previewCount;if(!n)return false;
        auto i=static_cast<std::ptrdiff_t>(graphicIndex)+delta;
        i=(i+static_cast<std::ptrdiff_t>(n))%static_cast<std::ptrdiff_t>(n);
        if(i<0||i>=static_cast<std::ptrdiff_t>(n))return false;
        return showGraphic(hwnd,static_cast<std::size_t>(i));
    }
    #endif
    const auto& anchor=openError?failedPath:current;
    if(anchor.empty()) return false;
    try {
        auto path=std::filesystem::absolute(anchor);
        auto dir=path.parent_path();
        const auto list=folderIndex.select(dir,path.filename().wstring(),delta);
        if(!list.size())return false;
        cpv::prefetch_adjacent({});
        // Visit each alternative once. If no other photo decodes, keep
        // the current image, zoom and rotation without reloading it.
        for(std::size_t index=0;index<list.size();++index){
            // Manual navigation suppresses dialogs but still presents
            // recoverable JPEGs. Timed slides skip damaged images.
            if(load(hwnd,(dir/list[static_cast<std::size_t>(index)]).wstring(),true,!quiet)){
                if(index+1<list.size()&&!quiet)try{
                    const auto following=index+1;
                    cpv::prefetch_adjacent(dir/list[static_cast<std::size_t>(following)]);
                }catch(...){ /* optional */ }
                return true;
            }
        }
    } catch(const std::exception&) { if(!quiet)MessageBoxW(hwnd,L"Cannot enumerate folder.",app,MB_OK|MB_ICONWARNING); }
    return false;
}
void changePage(HWND hwnd,bool forward,int channel=-1){
    if(!currentSnapshot||!document.count()||
       (channel<0&&(forward?document.index+1>=document.count():!document.index)))return;
    try{
        auto index=channel>=0?document.index:forward?document.index+1:document.index-1;
        TiffFile file(current);
        file.verify(current,*currentSnapshot);
        std::shared_ptr<cpv::SvgPage> prepared;
        cpv::Image next;
        TiffDocument pending;
        bool partialPage=false;
        bool reuse=document.book && !document.book->levels();
        if(document.book){
            // A page-local failure must not lock the cursor to its neighbour.
            // Keep the page number, but never show pixels from a different page.
            auto hit=document.history.take(index);
            if(hit.bytes){
                next=std::move(hit.overview);
                prepared=std::move(hit.page);
                pending.scan=std::move(hit.scan);
                pending.width=hit.width;
                pending.height=hit.height;
            }else{
                try{next=document.book->page(static_cast<unsigned>(index),&prepared);}
                catch(const std::runtime_error&){prepared.reset();}
                if(document.book->scan())pending.retainScan(next);
            }
            if(document.book->levels()){
                const auto selected=channel<0?document.channel:static_cast<unsigned>(channel);
                if(selected){
                    constexpr unsigned component[]={0,2,1,0,3};
                    for(size_t i=0;i<next.pixels.size();i+=4){
                        auto v=next.pixels[i+component[selected]];
                        next.pixels[i]=next.pixels[i+1]=next.pixels[i+2]=v;next.pixels[i+3]=255;
                    }
                }
            }
        }else{
            try{next=cpv::tiff_overview(file.input(),document.pages[index]);}
            catch(const std::runtime_error&){
                next=cpv::recover_tiff_rows(file.input(),document.pages[index].full.offset);
                partialPage=true;
            }
        }
        file.verify(current,*currentSnapshot);
        stopSlide(hwnd);resetAlphaDisplay();resetView();
        if(document.book){
            if(reuse && !document.turns)
                document.history.remember({document.index,std::move(image),document.vector,document.scan,
                                           document.width,document.height});
            document.scan=std::move(pending.scan);document.width=pending.width;document.height=pending.height;
            if(channel>=0)document.channel=static_cast<unsigned>(channel);
            document.index=index;document.turns=0;document.vector=std::move(prepared);
        }else{
            document.select(index);
            if(partialPage){document.width=next.width;document.height=next.height;}
        }
        if(reuse && next.width){detailQueue.suspend();detailActive=false;}
        else resetDetail();
        image=std::move(next);imageHasAlpha=hasTransparency(image);
        originalDisplayWidth=viewWidth();originalDisplayHeight=viewHeight();
        refreshButtons();
        auto title=std::filesystem::path(current).filename().wstring()+document.label()+(partialPage?L" [Partial TIFF] - ":L" - ")+app;
        SetWindowTextW(hwnd,title.c_str());
        InvalidateRect(hwnd,nullptr,FALSE);
    }catch(const std::exception&){MessageBeep(MB_ICONWARNING);}
}
double fit(HWND hwnd) {
    RECT r=viewRect(hwnd);
    if(!viewWidth()) return 1;
    return std::max(0.00001,std::min({1.0,double(std::max(1L,r.right))/viewWidth(),double(std::max(1L,r.bottom))/viewHeight()}));
}
void clampPan(HWND hwnd){
    const auto r=viewRect(hwnd);
    if(!viewWidth()||!viewHeight()){pan={};return;}
    pan=cpv::zoom_model::clamp_pan(r.right,r.bottom,viewWidth(),viewHeight(),zoom>0?zoom:fit(hwnd),pan);
}
cpv::zoom_model::Rect photoRect(HWND hwnd){
    const auto r=viewRect(hwnd);
    return cpv::zoom_model::draw_rect(r.right,r.bottom,viewWidth(),viewHeight(),zoom>0?zoom:fit(hwnd),pan);
}
void setZoom(HWND hwnd,double target,std::optional<cpv::zoom_model::Point> cursor){
    if(!viewWidth()||!viewHeight())return;
    const auto f=fit(hwnd),oldZ=zoom>0?zoom:f;
    const auto z=std::clamp(target,f,cpv::zoom_model::maximum);
    const auto next=z<=f*(1+1e-12)?0:z;
    if(zoom==next)return;
    const auto r=viewRect(hwnd);
    const bool wasFit=zoom==0;
    if(next==0)pan={};
    else pan=cpv::zoom_model::anchored_pan(r.right,r.bottom,viewWidth(),viewHeight(),oldZ,z,pan,cursor);
    zoom=next;
#ifdef CPV_EMBEDDED_GRAPHICS
    if(wasFit!=(zoom==0))refreshButtons();else syncZoomTrack(hwnd);
#endif
    invalidateView(hwnd);
}
void scale(HWND hwnd,double factor,std::optional<cpv::zoom_model::Point> cursor={}){
    if(!viewWidth())return;
    const auto f=fit(hwnd);
    setZoom(hwnd,cpv::zoom_model::apply_factor(zoom>0?zoom:f,factor,f),cursor);
}
void rotate(HWND hwnd,bool clockwise) {
    if(!image.width) return;
    try {
        const auto& pixels=displayPixels();
        cpv::Image out{image.height,image.width,std::vector<std::uint8_t>(pixels.size())};
        for(std::uint32_t y=0;y<image.height;++y) for(std::uint32_t x=0;x<image.width;++x) {
            auto nx=clockwise?image.height-1-y:y;
            auto ny=clockwise?x:image.width-1-x;
            auto from=(std::size_t(y)*image.width+x)*4;
            auto to=(std::size_t(ny)*out.width+nx)*4;
            std::copy_n(pixels.data()+from,4,out.pixels.data()+to);
        }
        if(document.width||document.vector||document.book){
            document.turns=(document.turns+(clockwise?1u:3u))%4;
            std::swap(document.width,document.height);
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
    if(drawPrepared(d))return;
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
constexpr wchar_t openErrorText[]=L"Cannot open image.\nThe image may be damaged, unsupported, or exceed memory limits.";
void drawPlaceholder(HDC dc,RECT view){
    if(view.right<=0||view.bottom<=0)return;
    int saved=SaveDC(dc);if(!saved)return;
    IntersectClipRect(dc,0,0,view.right,view.bottom);
    SetBkMode(dc,TRANSPARENT);SetTextColor(dc,full?RGB(244,244,244):RGB(34,34,34));
    const int pad=std::min<int>(px(12),view.right/12);
    InflateRect(&view,-pad,0);
    const wchar_t* text=gifDetailsOnly?
        L"No readable image rows in this damaged GIF.\nRight-click for Properties and Checksums.":
        document.book?L"Cannot display this page.\nUse PgUp or PgDn to continue reading.":
        openError&&noDicomPixels?L"This DICOM object contains no image pixels.":
        openError?openErrorText:L"Open or drop an image";
    const UINT flags=DT_CENTER|DT_WORDBREAK|DT_NOPREFIX;
    int n=std::max(9,MulDiv(px(14),cpv::ui::textScale(),100));
    HFONT font=nullptr;
    for(;;){
        font=CreateFontW(-n,0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,
            CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
        auto old=font?SelectObject(dc,font):nullptr;
        RECT measured=view;
        DrawTextW(dc,text,-1,&measured,flags|DT_CALCRECT);
        if(!font||n<=9||(measured.bottom<=view.bottom&&measured.right-measured.left<=view.right-view.left)){
            view.top=std::max(0L,(view.bottom-measured.bottom)/2);
            DrawTextW(dc,text,-1,&view,flags);
            break;
        }
        SelectObject(dc,old);DeleteObject(font);n=std::max(9,n-n/8);
    }
    RestoreDC(dc,saved);if(font)DeleteObject(font);
}
#include "viewer_detail.inc"
void paintPhoto(HWND hwnd, HDC dc, RECT view, cpv::zoom_model::Rect photo) {
    const int w = photo.right - photo.left, h = photo.bottom - photo.top;
    BITMAPINFO bi{};
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = static_cast<LONG>(image.width);
    bi.bmiHeader.biHeight = -static_cast<LONG>(image.height);
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    int saved = SaveDC(dc);
    IntersectClipRect(dc, 0, 0, view.right, view.bottom);
    const bool refine =
        (document.vector || document.scan || document.reduced()) && w > int(image.width) && h > int(image.height);
    SetStretchBltMode(dc, refine ? COLORONCOLOR : HALFTONE);
    SetBrushOrgEx(dc, 0, 0, nullptr);
    const auto& pixels=displayPixels();
    const auto *display = pixels.data();
    if (imageHasAlpha) {
        try {
            if (alphaDisplay.empty() || alphaDisplayFull != full) {
                alphaDisplay.resize(pixels.size());
                cpv::pixel_ops::convert(pixels.data(), alphaDisplay.data(), pixels.size() / 4,
                                        full ? cpv::pixel_ops::Op::black_canvas : cpv::pixel_ops::Op::white_canvas);
                alphaDisplayFull = full;
            }
            display = alphaDisplay.data();
        } catch (...) {
            resetAlphaDisplay();
            if (saved)
                RestoreDC(dc, saved);
            return;
        }
    }
    StretchDIBits(dc, photo.left, photo.top, w, h, 0, 0, image.width, image.height, display, &bi, DIB_RGB_COLORS,
                  SRCCOPY);
    try {
        drawDetail(hwnd, dc, view, photo);
    } catch (const std::exception &) { /* Keep the complete overview. */
    }
    if (saved)
        RestoreDC(dc, saved);
}

void paintClient(HWND hwnd,HDC dc){
        RECT r{}; GetClientRect(hwnd,&r); RECT view=viewRect(hwnd);
        HBRUSH bg=CreateSolidBrush(full?RGB(0,0,0):RGB(238,243,249));FillRect(dc,&view,bg);DeleteObject(bg);
        RECT toolbar=r;toolbar.top=view.bottom;
        if(RectVisible(dc,&toolbar))FillRect(dc,&toolbar,GetSysColorBrush(COLOR_BTNFACE));
#ifdef CPV_EMBEDDED_GRAPHICS
        if(!full&&RectVisible(dc,&toolbar)){
            if(preparedPanel.sourceDpi)blitPanel(dc,preparedPanel.normal,panelRect(hwnd));
        }
#endif
        if(!RectVisible(dc,&view))return;
        if(image.width && view.bottom>0) {
            const auto photo=photoRect(hwnd);
            paintPhoto(hwnd,dc,view,photo);
        } else if(!paintingStartup)drawPlaceholder(dc,view);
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

bool canInspect(){return (gifDetailsOnly||(image.width&&image.height))&&!current.empty()&&currentSnapshot.has_value();}
HMENU inspectionMenu(){
    auto menu=CreatePopupMenu();if(!menu)return nullptr;
    if(!AppendMenuW(menu,MF_STRING,CmdChecksums,L"Checksums")||
       !AppendMenuW(menu,MF_STRING,CmdProperties,L"Properties")){
        DestroyMenu(menu);return nullptr;
    }
    return menu;
}
bool inspectionPoint(HWND hwnd,WPARAM wp,LPARAM lp,POINT& screen){
    if(!canInspect()||inspectionActive||reinterpret_cast<HWND>(wp)!=hwnd)return false;
    auto view=viewRect(hwnd);
    if(view.right<=view.left||view.bottom<=view.top)return false;
    if(lp==static_cast<LPARAM>(-1)){
        screen={(view.left+view.right)/2,(view.top+view.bottom)/2};
        return ClientToScreen(hwnd,&screen)!=FALSE;
    }
    screen={GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};
    auto client=screen;
    return ScreenToClient(hwnd,&client)&&PtInRect(&view,client);
}
bool inspectCurrent(HWND hwnd,bool checksums,bool probe=false){
    if(!canInspect()||inspectionActive)return false;
    struct Guard{Guard(){inspectionActive=true;}~Guard(){inspectionActive=false;}} guard;
    cpv::InspectionTarget target{std::filesystem::path(current),*currentSnapshot,originalDisplayWidth,originalDisplayHeight};
    return cpv::show_inspection(hwnd,std::move(target),checksums,probe);
}
LRESULT CALLBACK proc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp) {
    switch(msg) {
    case WM_CREATE: {
        auto menu=CreateMenu(); auto file=CreatePopupMenu();
        AppendMenuW(file,MF_STRING,Open,L"&Open...\tCtrl+O");
#ifdef CPV_VIEWER_DIAGNOSTIC
        AppendMenuW(file,MF_STRING,CmdDiagnostic,L"Diagnostic...");
#endif
        AppendMenuW(menu,MF_POPUP,reinterpret_cast<UINT_PTR>(file),L"&File"); SetMenu(hwnd,menu);
        auto view=CreatePopupMenu();
        AppendMenuW(view,MF_STRING,Fit,L"&Fit to window\t0");AppendMenuW(view,MF_STRING,Actual,L"Actual size\t1");
        AppendMenuW(view,MF_STRING,Full,L"Full screen\tF11");AppendMenuW(view,MF_STRING,Slide,L"Slide show\tF5");
        AppendMenuW(menu,MF_POPUP,reinterpret_cast<UINT_PTR>(view),L"&View");AppendMenuW(menu,MF_STRING,Benchmark,L"&Benchmark");AppendMenuW(menu,MF_STRING,Update,L"&Update");AppendMenuW(menu,MF_STRING,About,L"&About");DrawMenuBar(hwnd);
        dpi=cpv::ui::dpi_for(hwnd);viewerIcons.apply(hwnd,dpi);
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
    case cpv::ui::dpi_changed:{
        if(!lp||!HIWORD(wp))return 0;
        dpi=HIWORD(wp);
        const RECT suggested=*reinterpret_cast<const RECT*>(lp);
        RECT bounds=suggested;
        if(full){
            MONITORINFO info{sizeof(info)};
            if(GetMonitorInfoW(MonitorFromRect(&suggested,MONITOR_DEFAULTTONEAREST),&info))bounds=info.rcMonitor;
        }
        viewerIcons.apply(hwnd,dpi);
        SetWindowPos(hwnd,nullptr,bounds.left,bounds.top,bounds.right-bounds.left,bounds.bottom-bounds.top,
            SWP_NOZORDER|SWP_NOACTIVATE);
        layout(hwnd);clampPan(hwnd);
        RedrawWindow(hwnd,nullptr,nullptr,RDW_INVALIDATE|RDW_FRAME|RDW_ALLCHILDREN);
        return 0;
    }
    case WM_KEYDOWN:
        if(!inspectionActive&&(wp==VK_LEFT||wp==VK_RIGHT)&&(GetKeyState(VK_CONTROL)&0x8000)){
            navigate(hwnd,wp==VK_LEFT?-1:1);return 0;
        }
        if(!inspectionActive&&document.book&&document.book->levels()&&wp>='0'&&wp<='4'&&(GetKeyState(VK_CONTROL)&0x8000)){
            changePage(hwnd,false,int(wp-'0'));return 0;
        }
        if(!inspectionActive&&(wp==VK_PRIOR||wp==VK_NEXT)&&document.count()){
            changePage(hwnd,wp==VK_NEXT);return 0;
        }
        return DefWindowProcW(hwnd,msg,wp,lp);
    case WM_GETMINMAXINFO:
        if(!full&&lp){
            RECT r{0,0,px(360),px(240)};
            if(cpv::ui::frame(&r,static_cast<DWORD>(GetWindowLongPtrW(hwnd,GWL_STYLE)),GetMenu(hwnd)!=nullptr,static_cast<DWORD>(GetWindowLongPtrW(hwnd,GWL_EXSTYLE)),dpi)){
                auto* info=reinterpret_cast<MINMAXINFO*>(lp);
                MONITORINFO monitor{sizeof(monitor)};
                if(GetMonitorInfoW(MonitorFromWindow(hwnd,MONITOR_DEFAULTTONEAREST),&monitor)&&dpi==cpv::ui::dpi_for(hwnd)){
                    r.right=std::min(r.right,r.left+monitor.rcWork.right-monitor.rcWork.left);
                    r.bottom=std::min(r.bottom,r.top+monitor.rcWork.bottom-monitor.rcWork.top);
                }
                info->ptMinTrackSize.x=std::max(info->ptMinTrackSize.x,r.right-r.left);
                info->ptMinTrackSize.y=std::max(info->ptMinTrackSize.y,r.bottom-r.top);
            }
        }
        return 0;
    case WM_SYSCOLORCHANGE:case WM_SETTINGCHANGE:
    case WM_SIZE:
        if(msg==WM_SIZE)animationVisibility(hwnd,wp==SIZE_MINIMIZED);
#ifdef CPV_EMBEDDED_GRAPHICS
        closeZoomPopup();
#endif
        layout(hwnd);clampPan(hwnd);InvalidateRect(hwnd,nullptr,FALSE);return 0;
    case WM_DRAWITEM:if(lp){drawButton(*reinterpret_cast<const DRAWITEMSTRUCT*>(lp));return TRUE;}return 0;
    case WM_LBUTTONDOWN:
        if(image.width && zoom>fit(hwnd) && GET_Y_LPARAM(lp)<viewRect(hwnd).bottom){dragging=true;lastMouse={GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};SetCapture(hwnd);SetCursor(LoadCursorW(nullptr,IDC_SIZEALL));}return 0;
    case WM_MOUSEMOVE:
        if(dragging){POINT p{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};const auto before=pan;pan.x+=p.x-lastMouse.x;pan.y+=p.y-lastMouse.y;lastMouse=p;clampPan(hwnd);if(pan.x!=before.x||pan.y!=before.y)invalidateView(hwnd);}return 0;
    case WM_LBUTTONUP:if(dragging){dragging=false;ReleaseCapture();}return 0;
    case WM_CAPTURECHANGED:dragging=false;return 0;
    case WM_TIMER:
        if(inspectionActive&&slideTimer&&wp==slideTimer)return 0;
        if(animationTimer&&wp==animationTimer){advanceAnimation(hwnd);return 0;}
        if(slideshow&&slideTimer&&wp==slideTimer){
            if(!navigate(hwnd,1,true)){
                stopSlide(hwnd);setFull(hwnd,false);
            }
        }
        return 0;
    case WM_DROPFILES: {
        auto drop=reinterpret_cast<HDROP>(wp);
        UINT n=DragQueryFileW(drop,0,nullptr,0);
        std::wstring path(n+1,L'\0'); DragQueryFileW(drop,0,path.data(),n+1); DragFinish(drop);
        path.resize(n); if(n&&!inspectionActive) load(hwnd,path); return 0;
    }
    case WM_MOUSEWHEEL:{
        if(inspectionActive)return 0;
        if(GET_KEYSTATE_WPARAM(wp)&MK_SHIFT){
            wheelRemainder=0;
            const int total=photoWheelRemainder+GET_WHEEL_DELTA_WPARAM(wp);
            // Coalesce a wheel burst to one photo per message. Loading
            // a new image resets both remainders, so save the fraction last.
            if(total>=WHEEL_DELTA||total<=-WHEEL_DELTA)navigate(hwnd,total>0?-1:1);
            photoWheelRemainder=total%WHEEL_DELTA;
            return 0;
        }
        photoWheelRemainder=0;
        wheelRemainder+=GET_WHEEL_DELTA_WPARAM(wp);
        const int notches=wheelRemainder/WHEEL_DELTA;wheelRemainder%=WHEEL_DELTA;
        if(notches){
            // Wheel lParam is signed screen coordinates, unlike WM_MOUSEMOVE.
            POINT screen{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)},client=screen;
            std::optional<cpv::zoom_model::Point> cursor;
            if(ScreenToClient(hwnd,&client)){
                bool onViewer=true;
#ifdef CPV_EMBEDDED_GRAPHICS
                if(zoomPopup&&IsWindowVisible(zoomPopup)){
                    RECT popup{};if(GetWindowRect(zoomPopup,&popup)&&PtInRect(&popup,screen))onViewer=false;
                }
#endif
                if(IsWindowVisible(hwnd)&&WindowFromPoint(screen)!=hwnd)onViewer=false;
                if(onViewer)cursor=cpv::zoom_model::Point{double(client.x),double(client.y)};
            }
            scale(hwnd,std::pow(1.25,notches),cursor);
        }
        return 0;
    }
    case WM_CONTEXTMENU:{
        POINT screen{};
        if(!inspectionPoint(hwnd,wp,lp,screen))return 0;
        if(auto menu=inspectionMenu()){
            inspectionActive=true;
            auto command=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_NONOTIFY|TPM_RIGHTBUTTON,screen.x,screen.y,0,hwnd,nullptr);
            inspectionActive=false;
            DestroyMenu(menu);
            if(command==CmdChecksums||command==CmdProperties)SendMessageW(hwnd,WM_COMMAND,command,0);
        }
        return 0;
    }
    case WM_COMMAND:
        if(inspectionActive)return 0;
        if((LOWORD(wp)>=HdrReset&&LOWORD(wp)<=HdrOutput)||(LOWORD(wp)>=HdrLayers&&LOWORD(wp)-HdrLayers<hdrView.labels.size())){
            changeHDR(hwnd,LOWORD(wp));return 0;
        }
        switch(LOWORD(wp)){
        case CmdChecksums:case CmdProperties:
            if(canInspect()&&!inspectCurrent(hwnd,LOWORD(wp)==CmdChecksums))
                MessageBoxW(hwnd,L"Unable to open image inspection.",app,MB_OK|MB_ICONWARNING);
            return 0;
#ifdef CPV_EMBEDDED_GRAPHICS
        case CmdZoomMenu:toggleZoomPopup(hwnd);return 0;
        case CmdToggleFit:if(image.width){if(zoom>0)resetView();else{zoom=1;pan={};}invalidateView(hwnd);}break;
#endif
#ifdef CPV_VIEWER_DIAGNOSTIC
        case CmdDiagnostic:{
            // Isolate the report worker, peak working set and lifetime from
            // ordinary viewing. Always launch this exact installed executable.
            std::wstring exe(32768,0);
            const auto n=GetModuleFileNameW(nullptr,exe.data(),DWORD(exe.size()));
            STARTUPINFOW si{};si.cb=sizeof(si);
            PROCESS_INFORMATION pi{};
            wchar_t command[]=L"ClassicPhotoViewer.exe --diagnostic";
            if(n&&n<exe.size()&&CreateProcessW(exe.c_str(),command,nullptr,nullptr,FALSE,0,nullptr,nullptr,&si,&pi)){
                CloseHandle(pi.hThread);CloseHandle(pi.hProcess);
            }else MessageBoxW(hwnd,L"Unable to open Diagnostic.",app,MB_OK|MB_ICONWARNING);
            break;
        }
#endif
        case Benchmark:if(!cpv::bench::show(hwnd))MessageBoxW(hwnd,L"Unable to open Benchmark.",app,MB_OK|MB_ICONWARNING);break;
        case Update:if(!cpv::show_update(hwnd,current))MessageBoxW(hwnd,L"Unable to open Update.",app,MB_OK|MB_ICONWARNING);break;
        case About:if(!cpv::show_about(hwnd))MessageBoxW(hwnd,L"Unable to open About.",app,MB_OK|MB_ICONWARNING);break;
        case Open:choose(hwnd);break;
        case Previous:case Next:
            navigate(hwnd,LOWORD(wp)==Next?1:-1);
            break;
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
    case WM_CLOSE:if(inspectionActive)return 0;return DefWindowProcW(hwnd,msg,wp,lp);
    case detailReady:if(detailActive)invalidateView(hwnd);return 0;
    case WM_ERASEBKGND:return 1; // WM_PAINT supplies the complete background and image together.
    case WM_PAINT: {
        PAINTSTRUCT ps{};HDC dc=BeginPaint(hwnd,&ps);
        if(dc&&!paintBuffered(hwnd,dc,ps.rcPaint))paintClient(hwnd,dc);
        EndPaint(hwnd,&ps);return 0;
    }
    case WM_PRINTCLIENT:paintClient(hwnd,reinterpret_cast<HDC>(wp));return 0;
    case WM_DESTROY:
        folderIndex.clear();
#ifdef CPV_EMBEDDED_GRAPHICS
        closeZoomPopup();
        if(tooltipWindow){DestroyWindow(tooltipWindow);tooltipWindow=nullptr;}
#endif
        resetDetail();clientBackBuffer.reset();resetAlphaDisplay();clearAnimation(hwnd);stopSlide(hwnd);if(savedMenu&&savedMenu!=GetMenu(hwnd))DestroyMenu(savedMenu);PostQuitMessage(0);return 0;
    default:return DefWindowProcW(hwnd,msg,wp,lp);
    }
}
#ifdef CPV_VISUAL_PROBE
namespace fs=std::filesystem;
struct Surface{
    HDC dc{};HBITMAP bitmap{};HGDIOBJ old{};std::uint8_t* pixels{};unsigned w,h;
    Surface(unsigned width,unsigned height):w(width),h(height){
        if(!w||!h||w>4096||h>4096)throw std::runtime_error("capture dimensions");
        BITMAPINFO bi{};bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
        bi.bmiHeader.biWidth=static_cast<LONG>(w);bi.bmiHeader.biHeight=-static_cast<LONG>(h);
        bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;bi.bmiHeader.biCompression=BI_RGB;
        dc=CreateCompatibleDC(nullptr);
        if(!dc)throw std::runtime_error("memory DC");
        void* ptr=nullptr;bitmap=CreateDIBSection(dc,&bi,DIB_RGB_COLORS,&ptr,nullptr,0);
        if(!bitmap||!ptr){if(bitmap)DeleteObject(bitmap);DeleteDC(dc);throw std::runtime_error("capture DIB");}
        old=SelectObject(dc,bitmap);
        if(!old||old==HGDI_ERROR){DeleteObject(bitmap);DeleteDC(dc);throw std::runtime_error("select DIB");}
        pixels=static_cast<std::uint8_t*>(ptr);
        std::fill_n(pixels,std::size_t(w)*h*4,0);
    }
    ~Surface(){SelectObject(dc,old);DeleteObject(bitmap);DeleteDC(dc);}
    Surface(const Surface&)=delete;Surface& operator=(const Surface&)=delete;
    cpv::Image read(){GdiFlush();cpv::Image im{w,h,std::vector<std::uint8_t>(pixels,pixels+std::size_t(w)*h*4)};
        for(std::size_t i=3;i<im.pixels.size();i+=4)im.pixels[i]=255;return im;}
};
void saveBitmap(const fs::path& path,const cpv::Image& im){
    BITMAPFILEHEADER f{};BITMAPINFOHEADER b{};
    f.bfType=0x4d42;f.bfOffBits=sizeof(f)+sizeof(b);f.bfSize=f.bfOffBits+static_cast<DWORD>(im.pixels.size());
    b.biSize=sizeof(b);b.biWidth=static_cast<LONG>(im.width);b.biHeight=-static_cast<LONG>(im.height);
    b.biPlanes=1;b.biBitCount=32;b.biCompression=BI_RGB;b.biSizeImage=static_cast<DWORD>(im.pixels.size());
    std::ofstream out(path,std::ios::binary|std::ios::trunc);
    out.write(reinterpret_cast<const char*>(&f),sizeof(f));out.write(reinterpret_cast<const char*>(&b),sizeof(b));
    out.write(reinterpret_cast<const char*>(im.pixels.data()),static_cast<std::streamsize>(im.pixels.size()));
    if(!out)throw std::runtime_error("write diagnostic bitmap");
}
cpv::Image sampleImage(){
    cpv::Image im{240,160,std::vector<std::uint8_t>(240*160*4)};
    constexpr std::array<std::array<unsigned,3>,4> colors{{{31,89,217},{193,142,37},{71,204,91},{211,63,154}}};
    for(unsigned y=0;y<im.height;++y)for(unsigned x=0;x<im.width;++x){
        auto c=colors[(y>=80?2:0)+(x>=120?1:0)];auto p=(std::size_t(y)*im.width+x)*4;
        for(unsigned k=0;k<3;++k)im.pixels[p+k]=static_cast<std::uint8_t>(c[k]);im.pixels[p+3]=255;
    }
    return im;
}
bool hasSample(const cpv::Image& im){
    constexpr std::array<std::array<int,3>,4> colors{{{31,89,217},{193,142,37},{71,204,91},{211,63,154}}};
    std::array<unsigned,4> counts{};
    for(std::size_t p=0;p<im.pixels.size();p+=4)for(unsigned i=0;i<4;++i){
        bool match=true;for(unsigned k=0;k<3;++k)if(std::abs(int(im.pixels[p+k])-colors[i][k])>5)match=false;
        if(match)++counts[i];
    }
    return std::all_of(counts.begin(),counts.end(),[](unsigned n){return n>=100;});
}
cpv::Image captureClient(HWND hwnd,unsigned mode,std::ostream& log,bool requireSample=true){
    RECT r{};GetClientRect(hwnd,&r);if(r.right<=0||r.bottom<=0)throw std::runtime_error("empty client");
    Surface surface(static_cast<unsigned>(r.right),static_cast<unsigned>(r.bottom));
    paintClient(hwnd,surface.dc);
    if(buttons.size()!=7)throw std::runtime_error("unexpected control count");
    const auto p=panelRect(hwnd);
    for(unsigned i=0;i<buttons.size();++i){
        auto b=buttons[i];RECT rect{},client{};GetWindowRect(b,&rect);GetClientRect(b,&client);
        MapWindowPoints(nullptr,hwnd,reinterpret_cast<POINT*>(&rect),2);
        if(rect.left<p.left||rect.top<p.top||rect.right>p.right||rect.bottom>p.bottom||
           client.right<=0||client.bottom<=0)throw std::runtime_error("control outside panel");
        if(mode==0)log<<"button "<<i<<" rect "<<rect.left<<","<<rect.top<<","<<rect.right<<","<<rect.bottom<<"\n";
        hotButton=(mode==2&&i==3)?b:nullptr;
        DRAWITEMSTRUCT item{};item.CtlType=ODT_BUTTON;item.CtlID=static_cast<UINT>(GetDlgCtrlID(b));
        item.itemAction=ODA_DRAWENTIRE;item.itemState=mode==1?ODS_DISABLED:mode==3&&i==3?ODS_SELECTED:0;
        item.hwndItem=b;item.hDC=surface.dc;item.rcItem=client;
        int saved=SaveDC(surface.dc);if(!saved)throw std::runtime_error("save capture DC");
        SetViewportOrgEx(surface.dc,rect.left,rect.top,nullptr);
        bool ok=drawPrepared(item);RestoreDC(surface.dc,saved);hotButton=nullptr;
        if(!ok)throw std::runtime_error("owner draw fallback in capture");
    }
    auto im=surface.read();if(requireSample&&!hasSample(im))throw std::runtime_error("fixture not rendered");
    return im;
}
bool verifyUiContract(HWND hwnd,std::ostream& log){
    HMENU menu=GetMenu(hwnd);if(!menu||GetMenuItemCount(menu)!=5)return false;
    wchar_t aboutLabel[32]{},updateLabel[32]{},benchmarkLabel[32]{};
    if(!GetMenuStringW(menu,2,benchmarkLabel,32,MF_BYPOSITION)||std::wstring(benchmarkLabel)!=L"&Benchmark"||GetMenuItemID(menu,2)!=Benchmark)return false;
    if(!GetMenuStringW(menu,3,updateLabel,32,MF_BYPOSITION)||std::wstring(updateLabel)!=L"&Update"||GetMenuItemID(menu,3)!=Update)return false;
    if(!GetMenuStringW(menu,4,aboutLabel,32,MF_BYPOSITION)||std::wstring(aboutLabel)!=L"&About"||GetMenuItemID(menu,4)!=About||!cpv::show_about(hwnd,true))return false;
    log<<"About native dialog: version/author/MIT license/read-only text/application icon, initial OK focus and empty selection PASS\n";
    constexpr const wchar_t* top[]={L"&File",L"&View"};
    constexpr UINT commands[][4]={{Open,0,0,0},{Fit,Actual,Full,Slide}};
    constexpr int counts[]={1,4};
    for(int i=0;i<2;++i){
        wchar_t label[128]{};
        if(!GetMenuStringW(menu,i,label,128,MF_BYPOSITION)||std::wstring(label)!=top[i])return false;
        auto sub=GetSubMenu(menu,i);if(!sub||GetMenuItemCount(sub)!=counts[i])return false;
        for(int j=0;j<counts[i];++j)if(GetMenuItemID(sub,j)!=commands[i][j])return false;
    }
    if(buttons.size()!=7||!tooltipWindow||SendMessageW(tooltipWindow,TTM_GETTOOLCOUNT,0,0)!=7){
        log<<"UI contract: tooltip registration or toolbar count mismatch; buttons="<<buttons.size()<<"\n";return false;
    }
    unsigned childCount=0;
    for(HWND child=GetWindow(hwnd,GW_CHILD);child;child=GetWindow(child,GW_HWNDNEXT)){
        if(std::find(buttons.begin(),buttons.end(),child)==buttons.end())return false;
        ++childCount;
    }
    if(childCount!=7)return false;
    constexpr int ids[]={CmdZoomMenu,CmdToggleFit,Previous,Slide,Next,RotateBack,Rotate};
    constexpr const wchar_t* labels[]={L"Zoom",L"Actual size",L"Previous (Left arrow)",L"Play slide show (F5)",L"Next (Right arrow)",L"Rotate counterclockwise",L"Rotate clockwise"};
    auto checkTip=[&](unsigned i,const wchar_t* expected){
        auto t=toolInfo(hwnd,buttons[i]);wchar_t text[128]{};t.lpszText=text;
        SendMessageW(tooltipWindow,TTM_GETTEXTW,128,reinterpret_cast<LPARAM>(&t));
        return std::wstring(text)==expected;
    };
    resetView();refreshButtons();
    for(unsigned i=0;i<7;++i){
        if(GetDlgCtrlID(buttons[i])!=ids[i]||!checkTip(i,labels[i])){log<<"UI contract: tooltip text or control ID mismatch at "<<i<<"\n";return false;}
    }
    zoom = 1;
    refreshButtons();
    if (!checkTip(1, L"Fit to window"))
        return false;
    resetView();
    refreshButtons();
    if (!checkTip(1, L"Actual size"))
        return false;
    log << "UI contract: File/View/Benchmark/Update/About 5/5, allowed menu commands 8/8, toolbar 7/7, English tooltips 8/8 "
           "PASS\n";
    return true;
}
// Production compositing path into two offscreen Windows DIBs. This times
// submission and blitting, not a monitor's vsync or physical input latency.
bool verifyDocumentZoom(HWND hwnd, const fs::path &fixture, std::ostream &log) {
    const std::string bytes = R"(%PDF-1.5
1 0 obj <</Type/Catalog/Pages 2 0 R>>endobj
2 0 obj <</Type/Pages/Kids[3 0 R]/MediaBox[0 0 256 144]>>endobj
3 0 obj <</Type/Page/Contents 4 0 R>>endobj
4 0 obj <<>>stream
1 0 0 rg 0 0 256 144 re f 0 0 1 rg 127.9375 0 0.125 144 re f
endstream
endobj
%%EOF)";
    cpv::ScenePlayback page(std::vector<std::uint8_t>(bytes.begin(), bytes.end()));
    auto commands = page.take_page();
    if (!commands || !currentSnapshot)
        return false;
    resetDetail();
    document = {};
    image = page.take_still();
    imageHasAlpha = false;
    LARGE_INTEGER freq{};
    QueryPerformanceFrequency(&freq);
    auto now = [&] {
        LARGE_INTEGER t{};
        QueryPerformanceCounter(&t);
        return t.QuadPart * 1000. / freq.QuadPart;
    };
    for (int width : {1920, 3840}) {
        const int height = width * 9 / 16;
        Surface buffer(width, height), screen(width, height);
        RECT view{0, 0, width, height};
        auto render = [&](int scale) {
            int x = width / 2, y = height / 2;
            paintPhoto(hwnd, buffer.dc, view, {x - 256 * scale, y - 144 * scale, x + 256 * scale, y + 144 * scale});
            BitBlt(screen.dc, 0, 0, width, height, buffer.dc, 0, 0, SRCCOPY);
            GdiFlush();
            auto sample = screen.pixels + 4 * (y * width + width / 4);
            return sample[2] > 248 && sample[0] < 8 && sample[1] < 8;
        };
        for (int detail : {0, 1}) {
            resetDetail();
            if (detail)
                document.vector = commands;
            else
                document.vector.reset();
            std::array<double, 20> times{};
            for (unsigned i = 0; i < times.size(); ++i) {
                auto start = now();
                if (!render(i % 2 ? 13 : 11))
                    return false;
                times[i] = now() - start;
            }
            std::sort(times.begin(), times.end());
            log << "PDF DIB width=" << width << " detail=" << detail << " dpi=" << dpi << " p50_ms=" << times[9]
                << " p95_ms=" << times[18] << std::endl;
        }
        resetDetail();
        auto start = now();
        bool sharp = false;
        while (now() - start < 10000) {
            if (!render(16))
                return false;
            auto center = screen.pixels + 4 * ((height / 2) * width + width / 2);
            if (center[0] > 248 && center[2] < 8) {
                sharp = true;
                break;
            }
            Sleep(2);
        }
        log<<"PDF DIB width="<<width<<" sharp_center_ms="<<now()-start<<" sharp="<<sharp<<std::endl;
        if(!sharp)return false;
    }
    resetDetail();
    return load(hwnd,fixture.wstring(),true);
}
bool verifyBufferedInteraction(HWND hwnd,const fs::path& fixture,std::ostream& log){
    if(!load(hwnd,fixture.wstring(),true))return false;
    RECT r{};GetClientRect(hwnd,&r);
    if(r.right<=0||r.bottom<=0)return false;
    Surface reference(static_cast<unsigned>(r.right),static_cast<unsigned>(r.bottom));
    Surface presented(static_cast<unsigned>(r.right),static_cast<unsigned>(r.bottom));
    const auto source=image.pixels;
    auto checkFrame=[&](){
        paintClient(hwnd,reference.dc);
        if(!paintBuffered(hwnd,presented.dc,r))return false;
        return reference.read().pixels==presented.read().pixels&&image.pixels==source;
    };
    if(!checkFrame()||!clientBackBuffer.bitmap())return false;
    const auto buffer=clientBackBuffer.bitmap();
    const auto before=presented.read().pixels;
    if(SendMessageW(hwnd,WM_ERASEBKGND,reinterpret_cast<WPARAM>(presented.dc),0)!=1||
       presented.read().pixels!=before)return false;
    const auto styleBrush=GetClassLongPtrW(hwnd,GCLP_HBRBACKGROUND);
    if(styleBrush)return false;
    unsigned frames=1;
    // Wheel zoom and drag messages exercise the production state changes.
    for(unsigned i=0;i<12;++i){
        SendMessageW(hwnd,WM_MOUSEWHEEL,MAKEWPARAM(0,120),MAKELPARAM(-30000,-30000));
        if(!checkFrame()||clientBackBuffer.bitmap()!=buffer)return false;
        ++frames;
    }
    const auto view=viewRect(hwnd);
    const int x=view.right/2,y=view.bottom/2;
    SendMessageW(hwnd,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(x,y));
    if(!dragging)return false;
    const auto initialPan=pan;
    for(unsigned i=1;i<=16;++i){
        SendMessageW(hwnd,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(x+int(i)*3,y+int(i)*2));
        if(!checkFrame()||clientBackBuffer.bitmap()!=buffer){SendMessageW(hwnd,WM_LBUTTONUP,0,0);return false;}
        ++frames;
    }
    SendMessageW(hwnd,WM_LBUTTONUP,0,0);
    if(dragging||(pan.x==initialPan.x&&pan.y==initialPan.y))return false;
    // A view-only presentation must not touch pixels in the toolbar.
    const auto prior=presented.read();
    SendMessageW(hwnd,WM_MOUSEWHEEL,MAKEWPARAM(0,static_cast<WORD>(-120)),MAKELPARAM(-30000,-30000));
    paintClient(hwnd,reference.dc);
    if(!paintBuffered(hwnd,presented.dc,view))return false;
    const auto actual=presented.read(),expected=reference.read();
    const auto offset=std::size_t(view.bottom)*r.right*4;
    if(!std::equal(actual.pixels.begin(),actual.pixels.begin()+offset,expected.pixels.begin())||
       !std::equal(actual.pixels.begin()+offset,actual.pixels.end(),prior.pixels.begin()+offset))return false;
    ++frames;
    if(!load(hwnd,fixture.wstring(),true))return false;
    log<<"Buffered interaction: "<<frames<<"/30 exact frames; no separate erase; reused DIB; view-only blit leaves toolbar unchanged; source pixels unchanged PASS\n";
    return frames==30;
}
bool verifyZoomNavigation(HWND hwnd,const fs::path& dir,const fs::path& fixture,std::ostream& log){
    auto testdir=dir/L"navigation-fixtures";fs::create_directories(testdir);
    auto first=testdir/L"01.bmp",bad=testdir/L"02.bmp",last=testdir/L"03.bmp";
    auto source=sampleImage();saveBitmap(first,source);saveBitmap(last,source);
    {std::ofstream f(bad,std::ios::binary);f<<"not a bitmap";if(!f)return false;}
    auto read=[](const fs::path& p){std::ifstream f(p,std::ios::binary);if(!f)throw std::runtime_error("fixture read");return std::vector<char>(std::istreambuf_iterator<char>(f),{});};
    auto firstBefore=read(first),lastBefore=read(last),badBefore=read(bad);
    if(!load(hwnd,first.wstring(),true)||zoom!=0||pan.x||pan.y)return false;
    SendMessageW(hwnd,WM_COMMAND,Previous,0);
    if(fs::path(current)!=last)return false;
    SendMessageW(hwnd,WM_COMMAND,Next,0);
    if(fs::path(current)!=first)return false;
    if(!createZoomPopup(hwnd,false)||!zoomTrack)return false;
    auto popup=zoomPopup;
    auto position=[&](int p){SendMessageW(zoomTrack,TBM_SETPOS,TRUE,p);SendMessageW(popup,WM_VSCROLL,TB_THUMBTRACK,reinterpret_cast<LPARAM>(zoomTrack));};
    if(SendMessageW(zoomTrack,TBM_GETPOS,0,0)!=100)return false;
    position(0);if(zoom!=16)return false;
    position(50);if(std::abs(zoom-cpv::zoom_model::from_position(50,fit(hwnd)))>1e-9)return false;
    pan={100000,100000};clampPan(hwnd);
    if(pan.x<0||pan.y<0||pan.x>=100000||pan.y>=100000)return false;
    position(100);if(zoom!=0||pan.x||pan.y)return false;
    closeZoomPopup();if(zoomPopup||zoomTrack)return false;
    SendMessageW(hwnd,WM_MOUSEWHEEL,MAKEWPARAM(0,60),MAKELPARAM(-30000,-30000));if(zoom!=0)return false;
    SendMessageW(hwnd,WM_MOUSEWHEEL,MAKEWPARAM(0,60),MAKELPARAM(-30000,-30000));if(std::abs(zoom-1.25*fit(hwnd))>1e-9)return false;
    SendMessageW(hwnd,WM_MOUSEWHEEL,MAKEWPARAM(0,static_cast<WORD>(-120)),MAKELPARAM(-30000,-30000));if(zoom!=0)return false;
    SendMessageW(hwnd,WM_COMMAND,Actual,0);if(zoom!=1)return false;
    SendMessageW(hwnd,WM_COMMAND,Fit,0);if(zoom!=0)return false;
    rotate(hwnd,true);if(image.width!=source.height||image.height!=source.width)return false;
    if(!navigate(hwnd,1,true)||fs::path(current)!=last||image.width!=source.width||zoom!=0)return false;
    auto wheelPhoto=[&](int delta){
        SendMessageW(hwnd,WM_MOUSEWHEEL,MAKEWPARAM(MK_SHIFT,static_cast<WORD>(delta)),0);
    };
    wheelPhoto(-60);if(fs::path(current)!=last||zoom!=0)return false;
    wheelPhoto(-60);if(fs::path(current)!=first||zoom!=0)return false;
    wheelPhoto(120);if(fs::path(current)!=last||zoom!=0)return false;
    log<<"Cyclic Previous, Next and Shift+wheel across both folder boundaries PASS\n";
    if(!navigate(hwnd,1,true)||fs::path(current)!=first||image.pixels!=source.pixels)return false;
    if(!navigate(hwnd,-1,true)||fs::path(current)!=last)return false;
    if(!navigate(hwnd,-1,true)||fs::path(current)!=first)return false;
    if(read(first)!=firstBefore||read(last)!=lastBefore||read(bad)!=badBefore)return false;
    if(!load(hwnd,fixture.wstring(),true))return false;
    log<<"Zoom/navigation: native trackbar 0/50/100, wheel accumulation, fit/actual, pan bounds, corrupt skip, edges, wrap, rotation reset, unchanged fixture bytes PASS\n";
    return true;
}
bool verifyAnchoredZoom(HWND hwnd,const fs::path& fixture,std::ostream& log){
    auto check=[&](bool ok,const char* what){log<<"Anchored zoom "<<what<<": "<<(ok?"PASS":"FAIL")<<"\n";log.flush();return ok;};
    if(!load(hwnd,fixture.wstring(),true))return false;
    const auto source=image.pixels;const auto snapshot=currentSnapshot;
    auto view=viewRect(hwnd);
    // Start at a scale where both axes exceed the viewport with room to pan.
    // Use a larger independent image if the runner desktop is exceptionally large.
    const auto z=std::max(double(view.right)/image.width,double(view.bottom)/image.height)*1.6;
    if(z>10||z<=fit(hwnd))return check(false,"test viewport range");
    setZoom(hwnd,z);
    const int x=view.right/2,y=view.bottom/2;
    SendMessageW(hwnd,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(x,y));
    SendMessageW(hwnd,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(x+31,y-23));
    SendMessageW(hwnd,WM_LBUTTONUP,0,0);
    if(!check(std::abs(pan.x)>0&&std::abs(pan.y)>0&&!dragging,"actual drag"))return false;
    auto sendWheel=[&](int delta,int cx,int cy){
        POINT pt{cx,cy};if(!ClientToScreen(hwnd,&pt))return false;
        SendMessageW(hwnd,WM_MOUSEWHEEL,MAKEWPARAM(0,static_cast<WORD>(delta)),MAKELPARAM(pt.x,pt.y));return true;
    };
    auto sameRect=[](const auto& a,const auto& b){return a.left==b.left&&a.top==b.top&&a.right==b.right&&a.bottom==b.bottom;};
    auto errorAt=[](const auto& old,const auto& now,double ax,double ay){
        return std::max(std::abs(now.left+(ax-old.left)*double(now.right-now.left)/(old.right-old.left)-ax),
                        std::abs(now.top+(ay-old.top)*double(now.bottom-now.top)/(old.bottom-old.top)-ay));
    };
    const int ax=x+view.right/9,ay=y-view.bottom/10;
    const auto start=photoRect(hwnd);const auto startPan=pan;const double startZoom=zoom;
    if(!sendWheel(60,ax,ay)||!check(zoom==startZoom&&sameRect(start,photoRect(hwnd)),"partial wheel no movement"))return false;
    if(!sendWheel(60,ax,ay)||!check(std::abs(zoom-startZoom*1.25)<1e-9&&errorAt(start,photoRect(hwnd),ax,ay)<=1.0,"cursor anchor after pan"))return false;
    if(!sendWheel(-120,ax,ay)||!check(std::abs(zoom-startZoom)<1e-9&&sameRect(start,photoRect(hwnd)),"cursor round trip"))return false;
    for(int i=0;i<30;++i)if(!sendWheel(120,ax,ay)||!sendWheel(-120,ax,ay))return false;
    if(!check(sameRect(start,photoRect(hwnd))&&std::abs(pan.x-startPan.x)<1e-7&&std::abs(pan.y-startPan.y)<1e-7,"30 cycles no drift"))return false;
    const auto before=photoRect(hwnd);
    if(!sendWheel(120,x,view.bottom+5)||!check(errorAt(before,photoRect(hwnd),view.right/2.0,view.bottom/2.0)<=1.0,"outside photo visible centre"))return false;
    if(!sendWheel(-120,x,view.bottom+5)||!check(sameRect(before,photoRect(hwnd)),"outside round trip"))return false;
    if(!sendWheel(240,ax,ay)||!check(std::abs(zoom-std::min(16.0,startZoom*1.5625))<1e-9,"multi-notch wheel"))return false;
    setZoom(hwnd,16);
    const auto maximumRect=photoRect(hwnd);const auto maximumPan=pan;
    if(!sendWheel(120,ax,ay)||!check(zoom==16&&sameRect(maximumRect,photoRect(hwnd))&&pan.x==maximumPan.x&&pan.y==maximumPan.y,"maximum no jump"))return false;
    pan={1e8,-1e8};clampPan(hwnd);
    const auto edge=photoRect(hwnd);
    if(!check(edge.left<=0&&edge.top<=0&&edge.right>=view.right&&edge.bottom>=view.bottom,"edge clamp no blank"))return false;
    SendMessageW(hwnd,WM_COMMAND,Fit,0);
    if(!check(zoom==0&&pan.x==0&&pan.y==0,"fit resets"))return false;
    SendMessageW(hwnd,WM_COMMAND,Actual,0);
    if(!check(zoom==1&&pan.x==0&&pan.y==0,"actual resets"))return false;
    if(!check(image.pixels==source&&currentSnapshot==snapshot&&snapshot&&cpv::snapshot_file(fixture)==*snapshot,"source bytes identity and pixels"))return false;
    resetView();return true;
}
// RC: same production wheel path under fullscreen, simulated layout DPI,
// mixed letterboxing, odd-size/portrait source and signed screen coordinates.
bool verifyRcZoom(HWND hwnd,const fs::path& dir,const fs::path& fixture,std::ostream& log){
    auto check=[&](bool ok,const char* what){log<<"RC zoom "<<what<<": "<<(ok?"PASS":"FAIL")<<"\n";log.flush();return ok;};
    const auto file=dir/L"rc-anchor-portrait.bmp";
    cpv::Image portrait{801,1201,std::vector<std::uint8_t>(801u*1201u*4u)};
    for(std::size_t i=0;i<portrait.pixels.size();i+=4){
        portrait.pixels[i]=static_cast<std::uint8_t>(i/4);
        portrait.pixels[i+1]=static_cast<std::uint8_t>(i/(4*801));
        portrait.pixels[i+2]=89;portrait.pixels[i+3]=255;
    }
    saveBitmap(file,portrait);
    const auto oldDpi=dpi;
    struct Restore{HWND hwnd;int d;~Restore(){if(full)setFull(hwnd,false);dpi=d;layout(hwnd);}} restore{hwnd,oldDpi};
    auto wheel=[&](int delta,int x,int y){
        POINT pt{x,y};if(!ClientToScreen(hwnd,&pt))return false;
        SendMessageW(hwnd,WM_MOUSEWHEEL,MAKEWPARAM(0,static_cast<WORD>(delta)),MAKELPARAM(pt.x,pt.y));return true;
    };
    auto error=[](const auto& a,const auto& b,double x,double y){
        return std::max(std::abs(b.left+(x-a.left)*double(b.right-b.left)/(a.right-a.left)-x),
                        std::abs(b.top+(y-a.top)*double(b.bottom-b.top)/(a.bottom-a.top)-y));
    };
    auto same=[](const auto& a,const auto& b){return a.left==b.left&&a.top==b.top&&a.right==b.right&&a.bottom==b.bottom;};
    unsigned cases=0;
    for(int d:{96,120,144,192}){
        dpi=d;layout(hwnd);
        for(bool fullscreen:{false,true}){
            if(!setFull(hwnd,fullscreen)||!load(hwnd,file.wstring(),true))return false;
            const auto v=viewRect(hwnd);const auto saved=currentSnapshot;
            if(v.right<100||v.bottom<100)return check(false,"viewport size");
            const double z=std::max(double(v.right)/image.width,double(v.bottom)/image.height)*1.6;
            if(z>10)return check(false,"viewport exceeds fixture range");
            setZoom(hwnd,z);
            pan={21,-19};clampPan(hwnd);
            const int x=v.right*3/5,y=v.bottom*2/5;
            const auto before=photoRect(hwnd);
            if(!wheel(120,x,y)||!check(error(before,photoRect(hwnd),x,y)<=1,"portrait cursor"))return false;
            if(!wheel(-120,x,y)||!check(same(before,photoRect(hwnd)),"portrait round trip"))return false;
            // Outside viewer (including signed negative screen coordinates).
            SendMessageW(hwnd,WM_MOUSEWHEEL,MAKEWPARAM(0,120),MAKELPARAM(-30000,-30000));
            if(!check(error(before,photoRect(hwnd),v.right/2.0,v.bottom/2.0)<=1,"outside visible centre"))return false;
            SendMessageW(hwnd,WM_MOUSEWHEEL,MAKEWPARAM(0,static_cast<WORD>(-120)),MAKELPARAM(-30000,-30000));
            if(!check(same(before,photoRect(hwnd)),"outside round trip"))return false;
            resetView();
            auto photo=photoRect(hwnd);
            const auto anchor=cpv::zoom_model::choose_anchor(v.right,v.bottom,photo);
            // At fit, the portrait may have letterbox. Compare fallback
            // with the independently specified visible-centre anchor.
            const auto oldZ=fit(hwnd);
            if(!wheel(120,-5,-5)||!check(std::abs(zoom-oldZ*1.25)<1e-9,"fit outside wheel"))return false;
            const auto expected=cpv::zoom_model::draw_rect(v.right,v.bottom,image.width,image.height,zoom,
                cpv::zoom_model::anchored_pan(v.right,v.bottom,image.width,image.height,oldZ,zoom,{},anchor));
            if(!check(same(expected,photoRect(hwnd)),"letterbox centre and clamp"))return false;
            if(!check(image.pixels==portrait.pixels&&saved&&cpv::snapshot_file(file)==*saved,"portrait source unchanged"))return false;
            if(!setFull(hwnd,false))return false;
            ++cases;
        }
    }
    dpi=oldDpi;layout(hwnd);
    if(!load(hwnd,fixture.wstring(),true))return false;
    log<<"RC zoom: "<<cases<<"/8 fullscreen/window and layout DPI cases PASS (simulated layout DPI; actual monitor DPI not changed)\n";
    return cases==8;
}
bool verifyFullscreenSlideshow(HWND hwnd,const fs::path& dir,const fs::path& fixture,std::ostream& log){
    auto first=dir/L"navigation-fixtures"/L"01.bmp",last=dir/L"navigation-fixtures"/L"03.bmp";
    auto check=[&](bool ok,const char* name){
        log<<"Fullscreen test "<<name<<": "<<(ok?"PASS":"FAIL")<<"; stage="<<fullStage<<"; error="<<fullError<<"\n";
        log.flush();return ok;
    };
    if(!check(load(hwnd,first.wstring(),true),"load fixture"))return false;
    auto menu=GetMenu(hwnd);auto style=GetWindowLongPtrW(hwnd,GWL_STYLE);
    WINDOWPLACEMENT placement{sizeof(placement)};RECT initialBounds{};
    if(!check(GetWindowPlacement(hwnd,&placement)&&GetWindowRect(hwnd,&initialBounds),"initial geometry"))return false;
    auto sameRect=[](const RECT& a,const RECT& b){return a.left==b.left&&a.top==b.top&&a.right==b.right&&a.bottom==b.bottom;};
    auto rectLog=[&](const char* name,const RECT& r){log<<name<<"="<<r.left<<","<<r.top<<","<<r.right<<","<<r.bottom<<"\n";};
    auto restored=[&](){
        WINDOWPLACEMENT now{sizeof(now)};RECT bounds{};
        if(!check(!full&&!slideshow&&!slideTimer,"stopped state"))return false;
        if(!check(GetMenu(hwnd)==menu,"restored menu"))return false;
        const auto actualStyle=GetWindowLongPtrW(hwnd,GWL_STYLE);
        log<<"Window style expected="<<style<<" actual="<<actualStyle<<"\n";
        if(!check(actualStyle==style,"restored style"))return false;
        if(!check(GetWindowPlacement(hwnd,&now)&&GetWindowRect(hwnd,&bounds),"restored geometry query"))return false;
        rectLog("initial bounds",initialBounds);rectLog("restored bounds",bounds);
        rectLog("initial placement",placement.rcNormalPosition);rectLog("restored placement",now.rcNormalPosition);
        if(!check((style&WS_VISIBLE)?sameRect(now.rcNormalPosition,placement.rcNormalPosition):sameRect(bounds,initialBounds),"restored geometry"))return false;
        for(auto button:buttons)if(!check((GetWindowLongPtrW(button,GWL_STYLE)&WS_VISIBLE)!=0,"restored toolbar button"))return false;
        return true;
    };
    auto fullState=[&](){
        if(!check(full,"fullscreen state")||!check(GetMenu(hwnd)==nullptr,"hidden menu")||!check(!zoomPopup&&!zoomTrack,"closed zoom popup"))return false;
        if(!check((GetWindowLongPtrW(hwnd,GWL_STYLE)&WS_OVERLAPPEDWINDOW)==0,"removed frame"))return false;
        for(auto button:buttons)if(!check((GetWindowLongPtrW(button,GWL_STYLE)&WS_VISIBLE)==0,"hidden toolbar button"))return false;
        RECT client{},view=viewRect(hwnd),bounds{};GetClientRect(hwnd,&client);
        MONITORINFO mi{sizeof(mi)};
        if(!check(GetMonitorInfoW(MonitorFromWindow(hwnd,MONITOR_DEFAULTTONEAREST),&mi)&&GetWindowRect(hwnd,&bounds),"monitor query"))return false;
        rectLog("client",client);rectLog("view",view);rectLog("window",bounds);rectLog("monitor",mi.rcMonitor);
        return check(sameRect(client,view),"full client canvas")&&check(sameRect(bounds,mi.rcMonitor),"monitor bounds");
    };
    if(!check(createZoomPopup(hwnd,false),"zoom popup creation"))return false;
    SendMessageW(hwnd,WM_COMMAND,Full,0);
    if(!fullState()||!check(!slideshow&&!slideTimer,"manual fullscreen without timer"))return false;
    {RECT r{};GetClientRect(hwnd,&r);Surface shot(static_cast<unsigned>(r.right),static_cast<unsigned>(r.bottom));
     paintClient(hwnd,shot.dc);auto im=shot.read();
     saveBitmap(dir/L"fullscreen.bmp",im);
     if(!check(hasSample(im)&&!im.pixels[0]&&!im.pixels[1]&&!im.pixels[2],"black canvas and image"))return false;}
    SendMessageW(hwnd,WM_COMMAND,CmdExitFullscreen,0);if(!restored())return false;
    SendMessageW(hwnd,WM_COMMAND,Slide,0);if(!fullState()||!check(slideshow&&slideTimer,"start slideshow timer"))return false;
    auto oldTimer=slideTimer;
    // Use actual WM_TIMER delivery once; remaining messages isolate state transitions.
    auto start=GetTickCount64();bool delivered=false;
    while(GetTickCount64()-start<6000&&!delivered){
        MSG msg{};
        if(PeekMessageW(&msg,hwnd,WM_TIMER,WM_TIMER,PM_REMOVE)){
            if(msg.wParam==oldTimer){DispatchMessageW(&msg);delivered=true;}
        }else Sleep(10);
    }
    log<<"Timer elapsed ms="<<(GetTickCount64()-start)<<"\n";
    if(!check(delivered&&fs::path(current)==last,"real timer and corrupt skip"))return false;
    SendMessageW(hwnd,WM_TIMER,oldTimer,0);if(!check(fs::path(current)==first,"cyclic wrap"))return false;
    SendMessageW(hwnd,WM_COMMAND,Slide,0);if(!restored())return false;
    SendMessageW(hwnd,WM_COMMAND,Slide,0);if(!fullState()||!check(slideTimer&&slideTimer!=oldTimer,"new timer generation"))return false;
    SendMessageW(hwnd,WM_TIMER,oldTimer,0);if(!check(fs::path(current)==first,"reject stale timer"))return false;
    SendMessageW(hwnd,WM_COMMAND,Full,0);if(!restored())return false;
    SendMessageW(hwnd,WM_TIMER,oldTimer,0);if(!check(fs::path(current)==first,"ignore stopped timer"))return false;
    auto single=dir/L"single-fixture";fs::create_directories(single);
    auto only=single/L"only.bmp";saveBitmap(only,sampleImage());
    if(!load(hwnd,only.wstring(),true))return false;
    SendMessageW(hwnd,WM_COMMAND,Actual,0);
    SendMessageW(hwnd,WM_COMMAND,Next,0);
    if(!check(zoom==1&&fs::path(current)==only,"single photo keeps zoom"))return false;
    {std::ofstream f(single/L"broken.bmp",std::ios::binary);f<<"invalid";if(!f)return false;}
    SendMessageW(hwnd,WM_COMMAND,Previous,0);
    if(!check(zoom==1&&!openError&&fs::path(current)==only,"unreadable neighbors preserve image"))return false;
    if(!check(startSlide(hwnd),"single image start")||!fullState())return false;
    SendMessageW(hwnd,WM_TIMER,slideTimer,0);
    if(!restored()||!check(fs::path(current)==only,"single image stop"))return false;
    if(!check(load(hwnd,fixture.wstring(),true),"restore reference fixture"))return false;
    log<<"Fullscreen/slideshow: all state transitions and real WM_TIMER delivery PASS\n";
    return true;
}
bool verifyFinalUi(HWND hwnd,const fs::path& dir,const fs::path& fixture,std::ostream& log){
    auto check=[&](bool ok,const char* name){log<<"Final UI "<<name<<": "<<(ok?"PASS":"FAIL")<<"\n";log.flush();return ok;};
    if(!check(!image.width&&current.empty()&&zoom==0,"empty startup"))return false;
    for(auto b:buttons)if(!check(!IsWindowEnabled(b),"empty toolbar disabled"))return false;
    SendMessageW(hwnd,WM_COMMAND,Actual,0);
    SendMessageW(hwnd,WM_COMMAND,Slide,0);
    SendMessageW(hwnd,WM_COMMAND,CmdZoomMenu,0);
    if(!check(!image.width&&zoom==0&&!slideshow&&!full&&!zoomPopup,"empty actions harmless"))return false;
    saveBitmap(dir/L"empty-window.bmp",captureClient(hwnd,1,log,false));
    // Load a Unicode filename through the actual WM_DROPFILES handler.
    auto unicode=dir/L"test-\u0410\u043b\u044c\u0444\u0430.bmp";
    saveBitmap(unicode,sampleImage());
    auto dropFile=[&](const fs::path& path){
        auto name=path.wstring();const auto bytes=(name.size()+2)*sizeof(wchar_t);
        HGLOBAL drop=GlobalAlloc(GMEM_MOVEABLE|GMEM_ZEROINIT,sizeof(DROPFILES)+bytes);
        if(!drop)return false;
        auto ptr=static_cast<unsigned char*>(GlobalLock(drop));
        if(!ptr){GlobalFree(drop);return false;}
        auto header=reinterpret_cast<DROPFILES*>(ptr);header->pFiles=sizeof(DROPFILES);header->fWide=TRUE;
        std::memcpy(ptr+sizeof(DROPFILES),name.c_str(),(name.size()+1)*sizeof(wchar_t));GlobalUnlock(drop);
        SendMessageW(hwnd,WM_DROPFILES,reinterpret_cast<WPARAM>(drop),0); // handler owns and finishes HDROP
        return true;
    };
    struct AccelGuard{HACCEL value;~AccelGuard(){if(value)DestroyAcceleratorTable(value);}} acc{createViewerAccelerators()};
    if(!acc.value)return false;
    auto key=[&](WPARAM vk){MSG msg{};msg.hwnd=hwnd;msg.message=WM_KEYDOWN;msg.wParam=vk;msg.lParam=1;return TranslateAcceleratorW(hwnd,acc.value,&msg)!=0;};
    {
        auto subdir=dir/L"book-fixtures";
        fs::create_directories(subdir);
        auto pdf=subdir/L"page-error.pdf";
        {std::ofstream stream(pdf,std::ios::binary);stream<<R"(%PDF-1.5
1 0 obj <</Type/Catalog/Pages 2 0 R>>endobj
2 0 obj <</Type/Pages/Kids[3 0 R 7 0 R 4 0 R]/MediaBox[0 0 8 5]>>endobj
3 0 obj <</Type/Page/Contents 5 0 R>>endobj
4 0 obj <</Type/Page/Contents 6 0 R>>endobj
5 0 obj <</Filter /ASCIIHexDecode>>stream
312030203020726720302030203820352072652066>
endstream
endobj
6 0 obj <<>>stream
0 0 1 rg 0 0 8 5 re f
endstream
endobj
7 0 obj <</Type/Page/Contents 9 0 R>>endobj
%%EOF)";}
        if(!check(dropFile(pdf)&&document.count()==3&&image.width,"book first page"))return false;
        const auto first=image.pixels;
        const auto neighbor=subdir/L"photo.bmp";
        saveBitmap(neighbor,sampleImage());
        auto page=[&](WPARAM vk){SendMessageW(hwnd,WM_KEYDOWN,vk,0);};
        page(VK_PRIOR);
        if(!check(!document.index&&fs::path(current)==pdf,"PgUp at first page stays in book"))return false;
        SendMessageW(hwnd,WM_COMMAND,Next,0);
        if(!check(fs::path(current)==neighbor&&key(VK_LEFT)&&fs::path(current)==pdf,
                  "toolbar and arrow switch between book and photo"))return false;
        page(VK_NEXT);
        if(!check(document.index==1&&!image.width&&!openError,"failed page keeps cursor"))return false;
        page(VK_NEXT);
        if(!check(document.index==2&&image.width&&image.pixels!=first,"continue after unreadable page"))return false;
        page(VK_NEXT);
        if(!check(document.index==2&&fs::path(current)==pdf,"PgDn at last page stays in book"))return false;
        page(VK_PRIOR);
        page(VK_PRIOR);
        if(!check(!document.index&&image.pixels==first,"return over unreadable page"))return false;
        page(VK_NEXT);
        SendMessageW(hwnd,WM_COMMAND,Previous,0);
        if(!check(fs::path(current)==neighbor&&key(VK_RIGHT)&&fs::path(current)==pdf&&
                  key(VK_RIGHT)&&fs::path(current)==neighbor,"leave unreadable page and cycle files"))return false;
    }
    if(!dropFile(unicode))return false;
    auto source=sampleImage();
    if(!check(fs::path(current)==unicode&&image.pixels==source.pixels,"Unicode drag/drop handler"))return false;
    for(auto b:buttons)if(!check(IsWindowEnabled(b)!=FALSE,"loaded toolbar enabled"))return false;
    // Same production dialog code, auto-close only in the diagnostic probe.
    auto menu=inspectionMenu();if(!menu)return false;
    wchar_t firstLabel[32]{},secondLabel[32]{};
    const bool menuOK=GetMenuItemCount(menu)==2&&GetMenuItemID(menu,0)==CmdChecksums&&GetMenuItemID(menu,1)==CmdProperties&&
        GetMenuStringW(menu,0,firstLabel,32,MF_BYPOSITION)&&GetMenuStringW(menu,1,secondLabel,32,MF_BYPOSITION)&&
        std::wstring(firstLabel)==L"Checksums"&&std::wstring(secondLabel)==L"Properties";
    DestroyMenu(menu);
    POINT screen{};
    if(!check(menuOK&&inspectionPoint(hwnd,reinterpret_cast<WPARAM>(hwnd),-1,screen),"inspection menu two commands and keyboard anchor"))return false;
    auto beforeInspect=image.pixels;
    if(!check(inspectCurrent(hwnd,false,true)&&inspectCurrent(hwnd,true,true)&&image.pixels==beforeInspect&&!inspectionActive,"native Properties and Checksums dialog smoke"))return false;
    log<<"Inspection context menu and native dialogs: worker completion, no initial selection, exact text and unchanged image PASS\n";
    auto missing=dir/L"not-present.bmp";
    auto old=current;auto oldPixels=image.pixels;
    if(!check(!load(hwnd,missing.wstring(),true)&&current==old&&image.pixels==oldPixels,"failed open preserves image"))return false;
    // Lossless RGB ramp from the independent JPEG XL fixture generator.
    const auto jxlDir=dir/L"jpeg-xl";
    fs::create_directories(jxlDir);
    const auto jxlSample=jxlDir/L"01-\u0424\u043e\u0442\u043e.JXL";
    constexpr unsigned char encoded[]={255,10,24,80,16,9,8,4,1,0,16,1,75,24,147,142,131,131,9,17,5,174,49,54,134,49,140,49,24,53,106,3,14,209,24,123,129,216,0,206,66,134,1,46,182,77,214,178,145,216,106,253,132,133,70,237,234,16,148,94,10,174,170,159,249,253,49,131,31,55,141,65,172,203,14,9,3,244,145,1};
    {std::ofstream output(jxlSample,std::ios::binary);output.write(reinterpret_cast<const char*>(encoded),sizeof(encoded));}
    if(!check(supportedExtension(jxlSample.wstring())&&dropFile(jxlSample)&&!openError&&
              image.width==7&&image.height==4&&image.pixels[108]==9&&image.pixels[109]==3&&image.pixels[110]==6,
              "JPEG XL drag/drop and exact ramp"))return false;
    if(!check(inspectCurrent(hwnd,false,true)&&inspectCurrent(hwnd,true,true)&&
              load(hwnd,unicode.wstring(),true)&&image.pixels==oldPixels,"JPEG XL inspection and return to BMP"))return false;
    {
        const auto dngPath=jxlDir/L"02-\u0424\u043e\u0442\u043e.DNG";
        constexpr unsigned char sensorData[]={73,73,42,0,8,0,0,0,13,0,0,1,4,0,1,0,0,0,4,0,0,0,1,1,4,0,1,0,0,0,4,0,0,0,2,1,3,0,1,0,0,0,8,0,0,0,3,1,3,0,1,0,0,0,1,0,0,0,6,1,3,0,1,0,0,0,35,128,0,0,17,1,4,0,1,0,0,0,170,0,0,0,21,1,3,0,1,0,0,0,1,0,0,0,22,1,4,0,1,0,0,0,4,0,0,0,23,1,4,0,1,0,0,0,16,0,0,0,141,130,3,0,2,0,0,0,2,0,2,0,142,130,1,0,4,0,0,0,0,1,1,2,18,198,1,0,4,0,0,0,1,4,0,0,29,198,4,0,1,0,0,0,255,0,0,0,0,0,0,0,255,0,255,0,0,0,0,0,255,0,255,0,0,0,0,0};
        {std::ofstream output(dngPath,std::ios::binary);output.write(reinterpret_cast<const char*>(sensorData),sizeof(sensorData));}
        if(!check(supportedExtension(dngPath.wstring())&&dropFile(dngPath)&&!openError&&image.width==4&&image.height==4&&
                  image.pixels[2]==255&&image.pixels[1]==0&&image.pixels[0]==0,"DNG drag/drop and Bayer RGB"))return false;
        if(!check(inspectCurrent(hwnd,false,true)&&inspectCurrent(hwnd,true,true)&&
                  load(hwnd,unicode.wstring(),true)&&image.pixels==oldPixels,"DNG inspection and return to BMP"))return false;
    }
    const auto badDir=dir/L"invalid";
    fs::create_directories(badDir);
    {
        // A grayscale JPEG with four blocks per row and only two of
        // four rows in its entropy stream. No external image fixtures.
        std::vector<std::uint8_t> bytes{255,216,255,219,0,67,0};
        bytes.insert(bytes.end(),64,8);
        bytes.insert(bytes.end(),{255,192,0,11,8,0,32,0,32,1,1,17,0,255,196,0,38});
        for(std::uint8_t selector:{0,16}){
            bytes.push_back(selector);bytes.push_back(1);bytes.insert(bytes.end(),16,0);
        }
        bytes.insert(bytes.end(),{255,218,0,8,1,1,0,0,63,0,0,0});
        const auto damaged=badDir/L"partial.jpg";
        {std::ofstream out(damaged,std::ios::binary);out.write(reinterpret_cast<const char*>(bytes.data()),bytes.size());}
        if(!check(!load(hwnd,damaged.wstring(),true)&&image.pixels==oldPixels,"quiet navigation skips truncated JPEG"))return false;
        wchar_t title[512]{};
        if(!check(dropFile(damaged)&&!openError&&image.width==32&&image.height==16&&
                  GetWindowTextW(hwnd,title,512)&&std::wstring_view(title).find(L"[Partial JPEG]")!=std::wstring_view::npos&&
                  cpv::read_image_bytes(damaged)==bytes,"explicit open shows labeled complete JPEG rows without writing"))return false;
        if(!check(load(hwnd,unicode.wstring(),true)&&image.pixels==oldPixels,"return from partial JPEG"))return false;
        const auto neighbor=badDir/L"before.bmp";
        saveBitmap(neighbor,source);
        if(!check(load(hwnd,neighbor.wstring(),true)&&!navigate(hwnd,1,true)&&fs::path(current)==neighbor&&
                  navigate(hwnd,1)&&fs::path(current)==damaged&&image.height==16&&
                  GetWindowTextW(hwnd,title,512)&&std::wstring_view(title).find(L"[Partial JPEG]")!=std::wstring_view::npos&&
                  navigate(hwnd,-1)&&fs::path(current)==neighbor&&load(hwnd,unicode.wstring(),true),
                  "manual navigation includes partial JPEG and timed playback skips it"))return false;
        log<<"Partial JPEG, warning, intact source and quiet navigation PASS\n";
    }
    for(const auto* filename:{L"corrupt.bmp",L"unknown.xyz"}){
        auto bad=badDir/filename;
        { std::ofstream out(bad,std::ios::binary);out<<"BM?"; }
        const bool handled=bad.extension()==L".bmp"?dropFile(bad):!load(hwnd,bad.wstring());
        if(!check(handled&&openError&&failedPath==bad.wstring()&&
           image.pixels.empty()&&!image.width&&current.empty()&&!currentSnapshot&&!slideshow,
           "explicit failure replaces image without a modal dialog"))return false;
        saveBitmap(dir/L"open-error.bmp",captureClient(hwnd,1,log,false));
        if(!check(load(hwnd,unicode.wstring(),true)&&!openError&&failedPath.empty()&&image.pixels==oldPixels,
                  "successful reopen clears placeholder"))return false;
    }
    log<<"Unsupported and corrupt files, inline error and successful reopen PASS\n";
    // Check the actual clockwise mapping, then four rotations must recover every sample.
    SendMessageW(hwnd,WM_COMMAND,Rotate,0);
    if(!check(image.width==source.height&&image.height==source.width,"rotate dimensions"))return false;
    for(unsigned y=0;y<source.height;++y)for(unsigned x=0;x<source.width;++x){
        auto from=(std::size_t(y)*source.width+x)*4;
        auto to=(std::size_t(x)*image.width+(source.height-1-y))*4;
        if(!std::equal(source.pixels.begin()+from,source.pixels.begin()+from+4,image.pixels.begin()+to))return check(false,"rotate pixel mapping");
    }
    for(int i=0;i<3;++i)SendMessageW(hwnd,WM_COMMAND,Rotate,0);
    if(!check(image.width==source.width&&image.height==source.height&&image.pixels==source.pixels,"four rotations exact"))return false;
    SendMessageW(hwnd,WM_COMMAND,RotateBack,0);SendMessageW(hwnd,WM_COMMAND,Rotate,0);
    if(!check(image.pixels==source.pixels,"inverse rotations exact"))return false;
    {
        const auto folder=dir/L"cyclic-keys";fs::create_directories(folder);
        auto start=folder/L"10.bmp",middle=folder/L"20.bmp",end=folder/L"30.bmp";
        for(const auto& f:{start,middle,end})saveBitmap(f,source);
        for(auto name:{L"00.bmp",L"40.bmp"}){std::ofstream f(folder/name,std::ios::binary);f<<"invalid";if(!f)return false;}
        if(!check(load(hwnd,start.wstring(),true)&&key(VK_LEFT)&&fs::path(current)==end&&
                  key(VK_RIGHT)&&fs::path(current)==start&&key(VK_RIGHT)&&fs::path(current)==middle&&
                  key(VK_LEFT)&&fs::path(current)==start,"arrow keys cycle and skip invalid edges"))return false;
    }
    if(!check(key('1')&&zoom==1,"actual size accelerator")||!check(key('0')&&zoom==0,"fit accelerator"))return false;
    if(!check(key(VK_ADD)&&zoom>fit(hwnd),"zoom accelerator")||!check(key(VK_SUBTRACT)&&zoom==0,"zoom out accelerator"))return false;
    if(!check(key(VK_F11)&&full,"F11 accelerator")||!check(key(VK_ESCAPE)&&!full,"Escape accelerator"))return false;
    if(!load(hwnd,fixture.wstring(),true))return false;
    unsigned scenarios=0;
    for(int d:{96,120,144,192}){
        dpi=d;
        for(int width:{420,900}){
            RECT wanted{0,0,px(width),px(width==420?260:600)};
            if(!AdjustWindowRectEx(&wanted,static_cast<DWORD>(GetWindowLongPtrW(hwnd,GWL_STYLE)),TRUE,static_cast<DWORD>(GetWindowLongPtrW(hwnd,GWL_EXSTYLE))))return false;
            if(!SetWindowPos(hwnd,nullptr,0,0,wanted.right-wanted.left,wanted.bottom-wanted.top,SWP_NOZORDER|SWP_NOACTIVATE|SWP_NOMOVE))return false;
            layout(hwnd);
            RECT client{};GetClientRect(hwnd,&client);auto panel=panelRect(hwnd);auto view=viewRect(hwnd);
            if(!check(panel.left>=0&&panel.right<=client.right&&panel.top>=view.bottom&&panel.bottom<=client.bottom,"DPI layout bounds"))return false;
            MINMAXINFO limits{};SendMessageW(hwnd,WM_GETMINMAXINFO,0,reinterpret_cast<LPARAM>(&limits));
            if(!check(limits.ptMinTrackSize.x>=px(360)&&limits.ptMinTrackSize.y>=px(240),"minimum window size"))return false;
            auto im=captureClient(hwnd,0,log);
            saveBitmap(dir/(L"matrix-"+std::to_wstring(d)+L"-"+std::to_wstring(width)+L".bmp"),im);
            ++scenarios;
        }
    }
    log<<"Final UI DPI/resize matrix: "<<scenarios<<"/8 PASS\n";
    // Isolate preparation, complete panel blits and single-control state changes.
    for(int d:{96,192,480}){
        LARGE_INTEGER hz{},start{},stop{};QueryPerformanceFrequency(&hz);
        auto begin=[&]{GdiFlush();QueryPerformanceCounter(&start);};
        auto us=[&]{GdiFlush();QueryPerformanceCounter(&stop);return (stop.QuadPart-start.QuadPart)*1e6/hz.QuadPart;};
        cpv::controls::Panel bank;
        begin();bank.prepare(d,GetSysColor(COLOR_BTNFACE));double cold=us();
        const auto& panel=bank.normal;
        Surface target(panel.width,panel.height);
        auto blit=[&](const cpv::Image& tile){
            blitPanel(target.dc,tile,{0,0,LONG(tile.width),LONG(tile.height)});
        };
        begin();blit(panel);double first=us();
        begin();for(int j=0;j<100;++j)blit(panel);double repeat=us()/100;
        begin();for(int j=0;j<400;++j)blit(bank.button(art::Control::slide,art::State(j%4)));
        double button=us()/400;
        log<<"Panel dpi="<<d<<" cache="<<bank.bytes()<<" prepare_us="<<cold
           <<" first_blit_us="<<first<<" panel_us="<<repeat<<" button_us="<<button<<"\n";
    }
    // Warm all render paths before measuring GDI object lifetime.
    for(unsigned i=0;i<4;++i)captureClient(hwnd,i,log);
    auto before=GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS);
    for(unsigned i=0;i<16;++i)captureClient(hwnd,i%4,log);
    auto after=GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS);
    log<<"GDI objects before="<<before<<" after="<<after<<"\n";
    if(!check(before!=0&&after<=before,"repeated render GDI lifetime"))return false;
    dpi=96;layout(hwnd);
    log<<"Final UI qualification: empty state, Unicode drop, failed open, exact rotation, accelerators, DPI/resize matrix and GDI lifetime PASS\n";
    return true;
}
// Diagnostic only: request access to an existing fixture without performing
// any write, rename, deletion, truncation or creation.
bool verifyFixtureAccess(const fs::path& dir,bool denied,std::ostream& log,bool jpeg=false,bool png=false,bool gif=false,bool tiff=false,bool webp=false,bool heif=false,bool avif=false){
    auto check=[&](const fs::path& path,DWORD access,DWORD flags,const char* name){
        SetLastError(0);
        HANDLE h=CreateFileW(path.c_str(),access,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
                             nullptr,OPEN_EXISTING,flags,nullptr);
        const DWORD error=h==INVALID_HANDLE_VALUE?GetLastError():0;
        if(h!=INVALID_HANDLE_VALUE)CloseHandle(h);
        const bool ok=denied?error==ERROR_ACCESS_DENIED:error==0;
        log<<"ACL "<<name<<" expected="<<(denied?"denied":"allowed")<<" error="<<error<<" "<<(ok?"PASS":"FAIL")<<"\n";
        log.flush();return ok;
    };
    const auto file=dir/(avif?L"03.AVIF":heif?L"03.HEIF":webp?L"03.WEBP":tiff?L"03.BTF":gif?L"03.GIF":png?L"03.PNG":jpeg?L"03.JPEG":L"03.bmp");
    const DWORD attrs=GetFileAttributesW(file.c_str());
    if(attrs==INVALID_FILE_ATTRIBUTES||(attrs&FILE_ATTRIBUTE_READONLY)){
        log<<"ACL control file must not have ReadOnly attribute\n";return false;
    }
    return check(file,GENERIC_WRITE,FILE_ATTRIBUTE_NORMAL,"file write handle")&&
           check(file,DELETE,FILE_ATTRIBUTE_NORMAL,"file delete handle")&&
           check(file,FILE_WRITE_ATTRIBUTES,FILE_ATTRIBUTE_NORMAL,"file attributes handle")&&
           check(dir,FILE_ADD_FILE,FILE_FLAG_BACKUP_SEMANTICS,"directory add-file handle")&&
           check(dir,FILE_ADD_SUBDIRECTORY,FILE_FLAG_BACKUP_SEMANTICS,"directory add-directory handle")&&
           check(dir,FILE_DELETE_CHILD,FILE_FLAG_BACKUP_SEMANTICS,"directory delete-child handle");
}
int accessProbe(const fs::path& dir,const fs::path& report,bool jpeg=false,bool png=false,bool gif=false,bool tiff=false,bool webp=false,bool heif=false,bool avif=false){
    std::ofstream log(report);
    return log&&verifyFixtureAccess(dir,false,log,jpeg,png,gif,tiff,webp,heif,avif)?0:67;
}
int heifGuiProbe(HWND hwnd,const fs::path& dir,const fs::path& report,bool acl,bool avif=false){
    try{
        std::ofstream log(report);if(!log)return 100;
        auto check=[&](bool ok,const char* s){log<<(avif?"AVIF GUI ":"HEIF GUI ")<<s<<": "<<(ok?"PASS":"FAIL")<<std::endl;if(!ok)throw std::runtime_error(s);};
        const auto first=dir/(avif?L"01.avif":L"01.heic"),bad=dir/(avif?L"02.avif":L"02.heic"),last=dir/(avif?L"03.AVIF":L"03.HEIF"),bmp=dir/L"04.bmp",jpg=dir/L"05.jpg";
        if(acl)check(verifyFixtureAccess(dir,true,log,false,false,false,false,false,!avif,avif),"ACL denied handles");
        auto expected=[&](const wchar_t* name){
            std::ifstream in(report.parent_path()/name,std::ios::binary);
            auto u32=[&](){std::uint32_t v=0;for(unsigned i=0;i<4;++i){const int c=in.get();if(c<0)throw std::runtime_error("fixture header");v|=std::uint32_t(c)<<(i*8);}return v;};
            const auto w=u32(),h=u32();if(!w||!h||w>2048||h>2048)throw std::runtime_error("fixture size");
            cpv::Image im;im.width=w;im.height=h;im.pixels.resize(std::size_t(w)*h*4);
            if(!in.read(reinterpret_cast<char*>(im.pixels.data()),static_cast<std::streamsize>(im.pixels.size()))||in.get()!=EOF)throw std::runtime_error("fixture raster");
            return im;
        };
        const auto a=expected(L"01.bgra"),b=expected(L"03.bgra");
        auto same=[&](const cpv::Image& im){return image.width==im.width&&image.height==im.height&&image.pixels==im.pixels&&!animation&&!animationTimer;};
        auto rejected=[&](const fs::path& p,std::size_t limit){
            try{(void)cpv::read_image_bytes(p,limit);return false;}catch(const std::runtime_error&){return true;}
        };
        check(rejected(dir/L"not-present.heic",cpv::image_input_limit)&&rejected(dir,cpv::image_input_limit)&&
              rejected(dir/L"zero.bin",cpv::image_input_limit)&&rejected(first,1),"bounded missing empty directory reads rejected");
        check((GetFileAttributesW(first.c_str())&FILE_ATTRIBUTE_READONLY)!=0,"read-only attribute");
        check(supportedExtension(L"x.HEIC")&&supportedExtension(L"x.HeIf")&&supportedExtension(L"x.AVIF")&&supportedExtension(L"x.AvIf")&&supportedExtension(L"x.avis"),"extension inventory");
        check(load(hwnd,first.wstring(),true)&&same(a)&&imageHasAlpha,"8-bit rotated alpha grid exact independent raster");
        check(inspectCurrent(hwnd,false,true)&&inspectCurrent(hwnd,true,true)&&same(a)&&!inspectionActive,"Properties and on-demand Checksums preserve raster");
        auto paintAlpha=[&](){
            auto before=image.pixels;const unsigned w=image.width,h=image.height;
            SendMessageW(hwnd,WM_COMMAND,Actual,0);
            RECT client{};GetClientRect(hwnd,&client);auto v=viewRect(hwnd);
            if(client.right<=0||client.bottom<=0||v.right<static_cast<LONG>(w)||v.bottom<static_cast<LONG>(h)||zoom!=1.0||pan.x||pan.y)return false;
            Surface shot(static_cast<unsigned>(client.right),static_cast<unsigned>(client.bottom));
            paintClient(hwnd,shot.dc);auto captured=shot.read();
            const int left=(v.right-static_cast<int>(w))/2,top=(v.bottom-static_cast<int>(h))/2;
            if(left<0||top<0||left+static_cast<int>(w)>client.right||top+static_cast<int>(h)>client.bottom)return false;
            const unsigned bg[]={full?0u:249u,full?0u:243u,full?0u:238u};bool partial=false;
            for(unsigned y=0;y<h;++y)for(unsigned x=0;x<w;++x){
                const std::size_t src=(std::size_t(y)*w+x)*4,dst=(std::size_t(top+y)*captured.width+left+x)*4;
                const unsigned alpha=before[src+3];partial|=alpha>0&&alpha<255;
                for(unsigned k=0;k<3;++k)
                    if(captured.pixels[dst+k]!=(unsigned(before[src+k])*alpha+bg[k]*(255-alpha)+127)/255)return false;
            }
            SendMessageW(hwnd,WM_COMMAND,Fit,0);return partial&&image.pixels==before;
        };
        check(paintAlpha(),"normal alpha paint exact");
        SendMessageW(hwnd,WM_COMMAND,Rotate,0);check(same(oriented(a,1)),"memory rotation exact");
        SendMessageW(hwnd,WM_COMMAND,RotateBack,0);check(same(a),"inverse rotation exact");
        SendMessageW(hwnd,WM_COMMAND,ZoomIn,0);check(zoom>fit(hwnd),"zoom");
        pan={10000,10000};clampPan(hwnd);check(pan.x<10000&&pan.y<10000,"pan clamp");
        SendMessageW(hwnd,WM_COMMAND,Actual,0);SendMessageW(hwnd,WM_COMMAND,Fit,0);check(zoom==0,"actual and fit");
        check(!load(hwnd,bad.wstring(),true)&&fs::path(current)==first&&same(a),"corrupt load rollback");
        check(navigate(hwnd,1,true)&&fs::path(current)==last&&same(b)&&imageHasAlpha,"skip corrupt uppercase 10-bit alpha exact");
        check(paintAlpha(),"10-bit alpha normal paint exact");
        check(setFull(hwnd,true)&&full&&paintAlpha()&&same(b),"10-bit alpha fullscreen paint exact");
        check(setFull(hwnd,false)&&!full,"exit fullscreen");
        check(navigate(hwnd,1,true)&&fs::path(current)==bmp&&!imageHasAlpha&&!animation&&!animationTimer,"HEIF to BMP");
        check(navigate(hwnd,1,true)&&fs::path(current)==jpg&&!imageHasAlpha&&!animation&&!animationTimer,"BMP to JPEG");
        check(navigate(hwnd,1,true)&&fs::path(current)==first&&navigate(hwnd,-1,true)&&fs::path(current)==jpg,"mixed folder cycles both ways");
        check(navigate(hwnd,-1,true)&&fs::path(current)==bmp,"JPEG to BMP");
        check(navigate(hwnd,-1,true)&&fs::path(current)==last&&same(b),"BMP to HEIF exact");
        check(navigate(hwnd,-1,true)&&fs::path(current)==first&&same(a),"reopen original orientation exact");
        check(startSlide(hwnd)&&slideTimer,"slideshow start");
        SendMessageW(hwnd,WM_TIMER,slideTimer,0);check(fs::path(current)==last&&same(b),"slideshow HEIF advance");
        SendMessageW(hwnd,WM_TIMER,slideTimer,0);check(fs::path(current)==bmp,"slideshow BMP advance");
        SendMessageW(hwnd,WM_TIMER,slideTimer,0);check(fs::path(current)==jpg,"slideshow JPEG advance");
        SendMessageW(hwnd,WM_TIMER,slideTimer,0);check(fs::path(current)==first&&same(a),"slideshow wrap exact");
        SendMessageW(hwnd,WM_COMMAND,CmdExitFullscreen,0);check(!full&&!slideshow&&!slideTimer,"slideshow stop");
        log<<(avif?"AVIF GUI operation qualification PASS\n":"HEIF GUI operation qualification PASS\n");return log?0:101;
    }catch(const std::exception&){return 102;}
}
int readOnlyProbe(HWND hwnd,const fs::path& dir,const fs::path& report,bool acl=false,bool jpeg=false,bool progressive=false,bool multiscan=false,bool cmyk=false,bool png=false,bool tiff=false){
    try{
        std::ofstream log(report);if(!log)return 50;
        auto check=[&](bool ok,const char* name){log<<"Read-only "<<name<<": "<<(ok?"PASS":"FAIL")<<"\n";log.flush();return ok;};
        const auto first=dir/(tiff?L"01.tif":png?L"01.png":jpeg?L"01.jpg":L"01.bmp"),bad=dir/(tiff?L"02.tiff":png?L"02.png":jpeg?L"02.jpeg":L"02.bmp"),last=dir/(tiff?L"03.BTF":png?L"03.PNG":jpeg?L"03.JPEG":L"03.bmp"),mixed=dir/L"04.bmp",mixedJpeg=dir/L"05.jpg";
        if(acl&&!verifyFixtureAccess(dir,true,log,jpeg,png,false,tiff))return 68;
        auto rejected=[&](const fs::path& p,std::size_t limit){
            try{(void)cpv::read_image_bytes(p,limit);return false;}catch(const std::runtime_error&){return true;}
        };
        if(!check(rejected(dir/L"not-present.bmp",cpv::image_input_limit),"missing source rejected without creation")||
           !check(rejected(dir,cpv::image_input_limit),"directory rejected")||
           !check(rejected(dir/L"zero.bin",cpv::image_input_limit),"empty file rejected")||
           !check(rejected(first,1),"bounded read rejected"))return 51;
        if(!check((GetFileAttributesW(first.c_str())&FILE_ATTRIBUTE_READONLY)!=0,"fixture read-only attribute")||
           !check(load(hwnd,first.wstring(),true),"open read-only file"))return 52;
        auto original=image.pixels;auto w=image.width,h=image.height;
        if(!check(inspectCurrent(hwnd,false,true)&&inspectCurrent(hwnd,true,true)&&image.pixels==original,"inspection dialogs on read-only fixture"))return 72;
        if(jpeg&&!check(w==(cmyk?13u:multiscan?19u:progressive?17u:31u)&&h==(cmyk?9u:multiscan?17u:progressive?9u:29u),cmyk?"CMYK signature dispatch and dimensions":multiscan?"Multiscan signature dispatch and dimensions":progressive?"SOF2 signature dispatch and dimensions":"JPEG signature dispatch and dimensions"))return 69;
        auto verifyAlphaPaint=[&](){
            if(!imageHasAlpha||image.width!=9||image.height!=5)return false;
            auto before=image.pixels;
            SendMessageW(hwnd,WM_COMMAND,Actual,0);
            RECT client{};GetClientRect(hwnd,&client);auto v=viewRect(hwnd);
            if(client.right<9||client.bottom<5||v.bottom<5||zoom!=1.0||pan.x||pan.y)return false;
            Surface shot(static_cast<unsigned>(client.right),static_cast<unsigned>(client.bottom));
            paintClient(hwnd,shot.dc);auto captured=shot.read();
            const int left=(v.right-9)/2,top=(v.bottom-5)/2;
            if(left<0||top<0||left+9>client.right||top+5>client.bottom)return false;
            const unsigned bg[]={full?0u:249u,full?0u:243u,full?0u:238u};
            bool partial=false;
            for(unsigned y=0;y<5;++y)for(unsigned x=0;x<9;++x){
                const std::size_t src=(y*9+x)*4,dst=(std::size_t(top+y)*captured.width+left+x)*4;
                const unsigned alpha=before[src+3];partial|=alpha>0&&alpha<255;
                for(unsigned k=0;k<3;++k){
                    const unsigned expected=(unsigned(before[src+k])*alpha+bg[k]*(255-alpha)+127)/255;
                    if(captured.pixels[dst+k]!=expected)return false;
                }
            }
            SendMessageW(hwnd,WM_COMMAND,Fit,0);
            return partial&&image.pixels==before;
        };
        if((png||tiff)&&(!check(w==9&&h==5&&imageHasAlpha,tiff?"TIFF signature dimensions and alpha":"PNG signature dimensions and alpha")||
                 !check(verifyAlphaPaint(),tiff?"TIFF alpha normal background, source pixels unchanged":"PNG alpha normal background, source pixels unchanged")))return 70;
        if(tiff){
            if(!check(!animation&&!animationTimer&&original.size()==9*5*4&&
                original[0]==83&&original[1]==41&&original[2]==17&&original[3]==128,
                "TIFF exact first pixel and no animation timer")||
               !check(supportedExtension(L"sample.TIFF")&&supportedExtension(L"sample.TF8")&&
                      supportedExtension(L"sample.BIGTIFF")&&supportedExtension(L"sample.BTF"),
                      "TIFF case-insensitive extension inventory"))return 71;
        }
        SendMessageW(hwnd,WM_COMMAND,Rotate,0);
        if(!check(image.width==h&&image.height==w,"memory rotation"))return 53;
        SendMessageW(hwnd,WM_COMMAND,ZoomIn,0);
        if(!check(zoom>fit(hwnd),"zoom"))return 54;
        pan={10000,10000};clampPan(hwnd);
        if(!check(pan.x<10000&&pan.y<10000,"pan clamp"))return 55;
        SendMessageW(hwnd,WM_COMMAND,Actual,0);SendMessageW(hwnd,WM_COMMAND,Fit,0);
        if(!check(zoom==0,"actual/fit"))return 56;
        auto rotated=image.pixels;
        if(!check(!load(hwnd,bad.wstring(),true)&&fs::path(current)==first&&image.pixels==rotated,"failed decode preserves image"))return 57;
        if(!check(navigate(hwnd,1,true)&&fs::path(current)==last,"navigate across corrupt source"))return 58;
        if(jpeg){
            if(!check(image.width==(cmyk?19u:multiscan?23u:progressive?19u:31u)&&image.height==(cmyk?15u:multiscan?21u:progressive?17u:33u),cmyk?"YCCK uppercase JPEG extension and dimensions":multiscan?"SOF1 uppercase JPEG extension and dimensions":"uppercase JPEG extension and dimensions")||
               !check(navigate(hwnd,1,true)&&fs::path(current)==mixed&&image.width==240&&image.height==160,"mixed JPEG to BMP")||
               !check(navigate(hwnd,1,true)&&fs::path(current)==first&&navigate(hwnd,-1,true)&&fs::path(current)==mixed,"mixed folder cycles both ways")||
               !check(navigate(hwnd,-1,true)&&fs::path(current)==last,"mixed BMP to JPEG"))return 69;
        }
        if(png||tiff){
            if(tiff&&!check(!animation&&!animationTimer&&image.pixels.size()==9*5*4&&image.pixels[0]==97&&image.pixels[1]==53&&image.pixels[2]==29&&image.pixels[3]==128,"BigTIFF exact first pixel and no animation timer"))return 71;
            if(!check(image.width==9&&image.height==5&&imageHasAlpha,tiff?"BigTIFF uppercase extension and alpha":"Adam7 indexed PNG uppercase extension")||
               !check(navigate(hwnd,1,true)&&fs::path(current)==mixed&&image.width==240&&image.height==160&&!imageHasAlpha,tiff?"mixed TIFF to BMP":"mixed PNG to BMP")||
               !check(navigate(hwnd,1,true)&&fs::path(current)==mixedJpeg&&image.width==31&&image.height==29&&!imageHasAlpha,"mixed BMP to JPEG")||
               !check(navigate(hwnd,1,true)&&fs::path(current)==first&&navigate(hwnd,-1,true)&&fs::path(current)==mixedJpeg,"mixed folder cycles both ways")||
               !check(navigate(hwnd,-1,true)&&fs::path(current)==mixed,"mixed JPEG to BMP")||
               !check(navigate(hwnd,-1,true)&&fs::path(current)==last&&imageHasAlpha,tiff?"mixed BMP to TIFF":"mixed BMP to PNG"))return 70;
        }
        if(!check(navigate(hwnd,-1,true)&&fs::path(current)==first&&image.pixels==original,"reopen restores original pixels"))return 58;
        SendMessageW(hwnd,WM_COMMAND,Full,0);
        if(!check(full,"fullscreen enter"))return 59;
        if((png||tiff)&&!check(verifyAlphaPaint(),tiff?"TIFF alpha fullscreen black background, source pixels unchanged":"PNG alpha fullscreen black background, source pixels unchanged"))return 70;
        SendMessageW(hwnd,WM_COMMAND,CmdExitFullscreen,0);
        if(!check(!full,"fullscreen exit"))return 60;
        if(!check(startSlide(hwnd)&&slideTimer,"slideshow start"))return 61;
        SendMessageW(hwnd,WM_TIMER,slideTimer,0);
        if(!check(fs::path(current)==last,"slideshow advance"))return 62;
        if(jpeg){
            SendMessageW(hwnd,WM_TIMER,slideTimer,0);
            if(!check(fs::path(current)==mixed,"mixed slideshow advance"))return 69;
        }
        if(png||tiff){
            SendMessageW(hwnd,WM_TIMER,slideTimer,0);
            if(!check(fs::path(current)==mixed,tiff?"TIFF slideshow BMP advance":"PNG slideshow BMP advance"))return 70;
            SendMessageW(hwnd,WM_TIMER,slideTimer,0);
            if(!check(fs::path(current)==mixedJpeg,tiff?"TIFF slideshow JPEG advance":"PNG slideshow JPEG advance"))return 70;
        }
        SendMessageW(hwnd,WM_TIMER,slideTimer,0);
        if(!check(fs::path(current)==first&&displayPixels()==original,"slideshow wrap"))return 63;
        SendMessageW(hwnd,WM_COMMAND,CmdExitFullscreen,0);
        if(!check(!full&&!slideshow&&!slideTimer,"slideshow stop"))return 64;
        log<<"Read-only operation probe PASS; external snapshot comparison follows after process exit\n";
        return log?0:65;
    }catch(const std::exception&){return 66;}
}
int apngGuiProbe(HWND hwnd,const fs::path& dir,const fs::path& report,bool acl){
    try{
        std::ofstream log(report);if(!log)return 80;
        auto check=[&](bool ok,const char* s){log<<"APNG GUI "<<s<<": "<<(ok?"PASS":"FAIL")<<std::endl;if(!ok)throw std::runtime_error(s);};
        const auto first=dir/L"01.png",last=dir/L"03.PNG",bad=dir/L"02.png",mixed=dir/L"04.bmp";
        if(acl)check(verifyFixtureAccess(dir,true,log,false,true),"ACL denied handles");
        check(load(hwnd,first.wstring(),true)&&animation&&animationTimer&&animation->index()==0,"open first animation");
        auto initial=displayPixels();auto old=animationTimer;
        // Actual delivery of one frame timer, not just a synthetic message.
        const auto start=GetTickCount64();bool delivered=false;MSG msg{};
        while(GetTickCount64()-start<3000){
            if(PeekMessageW(&msg,hwnd,WM_TIMER,WM_TIMER,PM_REMOVE)){
                if(msg.wParam==old){DispatchMessageW(&msg);delivered=true;break;}
                DispatchMessageW(&msg);
            }else Sleep(1);
        }
        check(delivered&&animation->index()==1&&animationTimer&&animationTimer!=old,"real WM_TIMER advance");
        auto second=displayPixels();
        SendMessageW(hwnd,WM_TIMER,old,0);
        check(animation->index()==1&&displayPixels()==second,"stale animation timer ignored");
        SendMessageW(hwnd,WM_COMMAND,Rotate,0);
        check(image.width==5&&image.height==7&&animationTurns==1,"rotate animation");
        auto timer=animationTimer;
        check(!load(hwnd,bad.wstring(),true)&&animationTimer==timer&&animationTurns==1,"failed load preserves animation");
        SendMessageW(hwnd,WM_TIMER,timer,0);
        check(animation->index()==0&&animation->completed_plays()==1&&displayPixels()==oriented(animation->image(),1).pixels,"loop reset preserves rotation");
        SendMessageW(hwnd,WM_COMMAND,RotateBack,0);
        check(displayPixels()==initial&&animationTurns==0,"inverse rotation");
        for(unsigned i=0;i<4;++i){check(animationTimer!=0,"finite loop timer");SendMessageW(hwnd,WM_TIMER,animationTimer,0);}
        check(animation->finished()&&!animationTimer&&animation->index()==1,"finite playback retains final frame");
        check(navigate(hwnd,1,true)&&fs::path(current)==last&&animation&&animationTimer,"skip corrupt, navigate APNG");
        check(setFull(hwnd,true)&&full,"fullscreen animation");
        timer=animationTimer;SendMessageW(hwnd,WM_TIMER,timer,0);
        check(animation->index()==1&&full,"fullscreen frame advance");
        check(setFull(hwnd,false)&&!full,"exit fullscreen");
        timer=animationTimer;
        check(navigate(hwnd,1,true)&&fs::path(current)==mixed&&!animation&&!animationTimer,"navigate static cancels animation");
        auto bmp=displayPixels();SendMessageW(hwnd,WM_TIMER,timer,0);
        check(displayPixels()==bmp,"old timer cannot change static image");
        check(navigate(hwnd,-1,true)&&animation&&animationTimer,"navigate back starts animation");
        check(startSlide(hwnd)&&slideTimer&&slideTimer!=animationTimer,"independent slideshow timer");
        SendMessageW(hwnd,WM_TIMER,slideTimer,0);
        check(fs::path(current)==mixed&&!animation&&!animationTimer&&slideshow,"slideshow advances to static image");
        stopSlide(hwnd);setFull(hwnd,false);
        check(!slideTimer&&!animationTimer,"stop and cleanup");
        // Use all six actual frame timers for a 3-play, two-frame
        // animation (30ms + ceil(7000/30)=234ms per play).
        const auto timed=dir/L"05.APNG";
        check(supportedExtension(timed.wstring())&&load(hwnd,timed.wstring(),true)&&animation&&animationTimer,"uppercase APNG extension");
        const auto timedStart=GetTickCount64();
        unsigned deliveredFrames=0;
        while(animationTimer&&GetTickCount64()-timedStart<5000){
            MSG next{};
            if(PeekMessageW(&next,hwnd,WM_TIMER,WM_TIMER,PM_REMOVE)){
                if(next.wParam==animationTimer)++deliveredFrames;
                DispatchMessageW(&next);
            }else Sleep(1);
        }
        const auto elapsed=GetTickCount64()-timedStart;
        log<<"APNG real timer 3 plays: nominal_ms=792 elapsed_ms="<<elapsed<<" events="<<deliveredFrames<<std::endl;
        check(animation&&animation->finished()&&animation->completed_plays()==3&&animation->index()==1&&!animationTimer&&deliveredFrames==6,"all six real timer events");
        // Generous upper bound for a loaded runner; diagnostic drift
        // reported, no claim of high precision or real-time guarantees.
        check(elapsed>=730&&elapsed<=4000,"finite wall-clock duration");
        return 0;
    }catch(const std::exception&){clearAnimation(hwnd);stopSlide(hwnd);return 81;}
}
int gifGuiProbe(HWND hwnd,const fs::path& dir,const fs::path& report,bool acl){
    try{
        std::ofstream log(report);if(!log)return 82;
        auto check=[&](bool ok,const char* name){log<<"GIF GUI "<<name<<": "<<(ok?"PASS":"FAIL")<<std::endl;if(!ok)throw std::runtime_error(name);};
        const auto first=dir/L"01.gif",bad=dir/L"02.gif",finite=dir/L"03.GIF",bmp=dir/L"04.bmp",still=dir/L"05.gif",apng=dir/L"06.apng",once=dir/L"07.gif";
        if(acl)check(verifyFixtureAccess(dir,true,log,false,false,true),"ACL denied handles");
        check((GetFileAttributesW(first.c_str())&FILE_ATTRIBUTE_READONLY)!=0,"read-only attribute");
        check(load(hwnd,first.wstring(),true)&&animation&&animationTimer&&image.width==9&&image.height==7&&imageHasAlpha,"open transparent infinite GIF");
        const auto initial=displayPixels();auto old=animationTimer;
        const auto start=GetTickCount64();bool delivered=false;MSG msg{};
        while(GetTickCount64()-start<3000){
            if(PeekMessageW(&msg,hwnd,WM_TIMER,WM_TIMER,PM_REMOVE)){
                if(msg.wParam==old){DispatchMessageW(&msg);delivered=true;break;}
                DispatchMessageW(&msg);
            }else Sleep(1);
        }
        check(delivered&&animation->index()==1&&animationTimer!=old&&animationTimer,"real WM_TIMER advance");
        const auto second=displayPixels();SendMessageW(hwnd,WM_TIMER,old,0);
        check(animation->index()==1&&displayPixels()==second,"stale timer ignored");
        SendMessageW(hwnd,WM_COMMAND,Rotate,0);
        check(image.width==7&&image.height==9&&animationTurns==1,"rotate animated GIF");
        const auto preserved=displayPixels();const auto timer=animationTimer;
        check(!load(hwnd,bad.wstring(),true)&&animationTimer==timer&&displayPixels()==preserved&&animationTurns==1&&fs::path(current)==first,"failed load preserves animation");
        for(unsigned i=0;i<3;++i){check(animationTimer!=0,"infinite timer active");SendMessageW(hwnd,WM_TIMER,animationTimer,0);}
        check(animation->index()==0&&animation->completed_plays()==1&&displayPixels()==oriented(animation->image(),1).pixels,"loop reset preserves rotation");
        SendMessageW(hwnd,WM_COMMAND,RotateBack,0);
        check(displayPixels()==initial&&animationTurns==0,"inverse rotation");
        for(unsigned i=0;i<8;++i){check(animationTimer!=0,"repeat timer active");SendMessageW(hwnd,WM_TIMER,animationTimer,0);}
        check(animation->completed_plays()==3&&animation->index()==0&&displayPixels()==initial&&!animation->finished(),"infinite GIF continues cycling");
        // Longer sequence of real Windows timer events: no synthetic advancement.
        const auto longStart=GetTickCount64();unsigned longEvents=0;
        while(longEvents<40&&GetTickCount64()-longStart<12000){
            MSG next{};
            if(PeekMessageW(&next,hwnd,WM_TIMER,WM_TIMER,PM_REMOVE)){
                if(next.wParam==animationTimer)++longEvents;
                DispatchMessageW(&next);
            }else Sleep(1);
        }
        const auto longElapsed=GetTickCount64()-longStart;
        log<<"GIF real timer 10 infinite plays: nominal_ms=2400 elapsed_ms="<<longElapsed<<" events="<<longEvents<<std::endl;
        check(longEvents==40&&animation&&animationTimer&&animation->completed_plays()==13&&animation->index()==0&&displayPixels()==initial,"10 real infinite plays exact");
        check(longElapsed>=2200&&longElapsed<=10000,"long timer duration");
        // Binary-alpha paint at actual size: test both normal and full screen.
        auto verifyGifPaint=[&](){
            const auto before=displayPixels();
            SendMessageW(hwnd,WM_COMMAND,Actual,0);
            RECT client{};GetClientRect(hwnd,&client);auto v=viewRect(hwnd);
            if(client.right<9||client.bottom<7||v.bottom<7||zoom!=1.0||pan.x||pan.y)return false;
            Surface shot(static_cast<unsigned>(client.right),static_cast<unsigned>(client.bottom));
            paintClient(hwnd,shot.dc);auto captured=shot.read();
            const int left=(v.right-9)/2,top=(v.bottom-7)/2;
            if(left<0||top<0||left+9>client.right||top+7>client.bottom)return false;
            const unsigned bg[]={full?0u:249u,full?0u:243u,full?0u:238u};
            bool transparent=false,opaque=false;
            for(unsigned y=0;y<7;++y)for(unsigned x=0;x<9;++x){
                const std::size_t from=(y*9+x)*4,to=(std::size_t(top+y)*captured.width+left+x)*4;
                const unsigned alpha=before[from+3];
                if(alpha!=0&&alpha!=255)return false;
                transparent|=alpha==0;opaque|=alpha==255;
                for(unsigned k=0;k<3;++k)if(captured.pixels[to+k]!=(alpha?before[from+k]:bg[k]))return false;
            }
            SendMessageW(hwnd,WM_COMMAND,Fit,0);
            return transparent&&opaque&&displayPixels()==before;
        };
        check(verifyGifPaint(),"GIF alpha normal exact");
        check(setFull(hwnd,true)&&full&&verifyGifPaint(),"GIF alpha fullscreen exact");
        check(setFull(hwnd,false)&&!full,"leave transparent GIF fullscreen");
        check(navigate(hwnd,1,true)&&fs::path(current)==finite&&animation&&animationTimer&&!imageHasAlpha,"skip corrupt GIF and uppercase extension");
        check(setFull(hwnd,true)&&full,"fullscreen");
        const auto finiteStart=GetTickCount64();unsigned events=0;
        while(animationTimer&&GetTickCount64()-finiteStart<6000){
            MSG next{};
            if(PeekMessageW(&next,hwnd,WM_TIMER,WM_TIMER,PM_REMOVE)){
                if(next.wParam==animationTimer)++events;
                DispatchMessageW(&next);
            }else Sleep(1);
        }
        const auto elapsed=GetTickCount64()-finiteStart;
        log<<"GIF real timer 3 plays: nominal_ms=720 elapsed_ms="<<elapsed<<" events="<<events<<std::endl;
        check(animation&&animation->finished()&&!animationTimer&&animation->index()==3&&animation->completed_plays()==3&&events==12,"finite GIF retains final frame");
        check(elapsed>=650&&elapsed<=5000,"finite wall-clock duration");
        check(setFull(hwnd,false)&&!full,"exit fullscreen");
        check(navigate(hwnd,1,true)&&fs::path(current)==bmp&&!animation&&!animationTimer,"GIF to BMP");
        check(navigate(hwnd,1,true)&&fs::path(current)==still&&!animation&&!animationTimer&&image.width==7&&image.height==5&&imageHasAlpha,"static transparent GIF has no timer");
        SendMessageW(hwnd,WM_COMMAND,Rotate,0);check(image.width==5&&image.height==7,"static GIF rotate");
        check(navigate(hwnd,1,true)&&fs::path(current)==apng&&animation&&animationTimer,"GIF to APNG");
        old=animationTimer;
        check(navigate(hwnd,1,true)&&fs::path(current)==once&&animation&&animationTimer&&animationTimer!=old,"APNG to once GIF");
        SendMessageW(hwnd,WM_TIMER,old,0);check(animation->index()==0,"old APNG timer ignored");
        for(unsigned i=0;i<4;++i){check(animationTimer!=0,"once timer active");SendMessageW(hwnd,WM_TIMER,animationTimer,0);}
        check(animation->finished()&&!animationTimer&&animation->completed_plays()==1&&animation->index()==3,"no loop extension plays once");
        check(load(hwnd,first.wstring(),true)&&animationTimer&&animation->index()==0&&displayPixels()==initial,"reopen resets GIF");
        check(startSlide(hwnd)&&slideTimer&&slideTimer!=animationTimer,"independent slideshow timer");
        old=animationTimer;SendMessageW(hwnd,WM_TIMER,slideTimer,0);
        check(fs::path(current)==finite&&animationTimer&&animationTimer!=old&&animation->index()==0&&slideshow,"slideshow replaces GIF");
        SendMessageW(hwnd,WM_TIMER,old,0);check(animation->index()==0,"stale GIF timer ignored after replacement");
        stopSlide(hwnd);setFull(hwnd,false);clearAnimation(hwnd);
        check(!animation&&!animationTimer&&!slideTimer,"cleanup");
        return 0;
    }catch(const std::exception&){clearAnimation(hwnd);stopSlide(hwnd);return 83;}
}
int webpGuiProbe(HWND hwnd,const fs::path& dir,const fs::path& report,bool acl){
    try{
        std::ofstream log(report);if(!log)return 84;
        auto check=[&](bool ok,const char* name){log<<"WebP GUI "<<name<<": "<<(ok?"PASS":"FAIL")<<std::endl;if(!ok)throw std::runtime_error(name);};
        const auto first=dir/L"01.webp",bad=dir/L"02.webp",finite=dir/L"03.WEBP",bmp=dir/L"04.bmp",still=dir/L"05.webp",single=dir/L"06.webp",gif=dir/L"07.gif";
        if(acl)check(verifyFixtureAccess(dir,true,log,false,false,false,false,true),"ACL denied handles");
        check((GetFileAttributesW(first.c_str())&FILE_ATTRIBUTE_READONLY)!=0,"read-only attribute");
        check(supportedExtension(finite.wstring()),"uppercase extension");
        check(load(hwnd,first.wstring(),true)&&animation&&animationTimer&&animation->index()==0&&image.width==6&&image.height==4&&imageHasAlpha,"open transparent infinite WebP");
        const auto initial=displayPixels();auto old=animationTimer;
        const auto start=GetTickCount64();bool delivered=false;MSG msg{};
        while(GetTickCount64()-start<3000){
            if(PeekMessageW(&msg,hwnd,WM_TIMER,WM_TIMER,PM_REMOVE)){
                if(msg.wParam==old){DispatchMessageW(&msg);delivered=true;break;}
                DispatchMessageW(&msg);
            }else Sleep(1);
        }
        check(delivered&&animation->index()==1&&animationTimer&&animationTimer!=old,"real WM_TIMER advance");
        const auto second=displayPixels();check(second!=initial,"changed canvas");
        SendMessageW(hwnd,WM_TIMER,old,0);check(animation->index()==1&&displayPixels()==second,"stale timer ignored");
        SendMessageW(hwnd,WM_COMMAND,Rotate,0);check(image.width==4&&image.height==6&&animationTurns==1,"rotate animated WebP");
        const auto preserved=displayPixels();const auto timer=animationTimer;
        check(!load(hwnd,bad.wstring(),true)&&animationTimer==timer&&displayPixels()==preserved&&animationTurns==1&&fs::path(current)==first,"failed load preserves animation");
        SendMessageW(hwnd,WM_TIMER,animationTimer,0);
        SendMessageW(hwnd,WM_COMMAND,RotateBack,0);
        check(animation->index()==0&&animation->completed_plays()==1&&displayPixels()==initial&&animationTurns==0,"loop reset and inverse rotation");
        for(unsigned j=0;j<6;++j){check(animationTimer!=0,"infinite timer active");SendMessageW(hwnd,WM_TIMER,animationTimer,0);}
        check(animation->index()==0&&animation->completed_plays()==4&&displayPixels()==initial&&!animation->finished(),"infinite repeated canvases");
        auto verifyWebpPaint=[&](){
            const auto before=displayPixels();const unsigned w=image.width,h=image.height;
            SendMessageW(hwnd,WM_COMMAND,Actual,0);
            RECT client{};GetClientRect(hwnd,&client);auto v=viewRect(hwnd);
            if(client.right<int(w)||client.bottom<int(h)||v.bottom<int(h)||zoom!=1.0||pan.x||pan.y)return false;
            Surface shot(static_cast<unsigned>(client.right),static_cast<unsigned>(client.bottom));
            paintClient(hwnd,shot.dc);auto captured=shot.read();
            const int left=(v.right-int(w))/2,top=(v.bottom-int(h))/2;
            if(left<0||top<0||left+int(w)>client.right||top+int(h)>client.bottom)return false;
            const unsigned bg[]={full?0u:249u,full?0u:243u,full?0u:238u};
            bool partial=false;
            for(unsigned y=0;y<h;++y)for(unsigned x=0;x<w;++x){
                const std::size_t from=(std::size_t(y)*w+x)*4,to=(std::size_t(top+y)*captured.width+left+x)*4;
                const unsigned alpha=before[from+3];partial|=alpha>0&&alpha<255;
                for(unsigned k=0;k<3;++k){
                    const unsigned expected=(unsigned(before[from+k])*alpha+bg[k]*(255-alpha)+127)/255;
                    if(captured.pixels[to+k]!=expected)return false;
                }
            }
            SendMessageW(hwnd,WM_COMMAND,Fit,0);
            return partial&&displayPixels()==before;
        };
        check(verifyWebpPaint(),"animated alpha normal exact");
        check(setFull(hwnd,true)&&full&&verifyWebpPaint(),"animated alpha fullscreen exact");
        check(setFull(hwnd,false)&&!full,"leave alpha fullscreen");
        check(navigate(hwnd,1,true)&&fs::path(current)==finite&&animation&&animationTimer,"skip corrupt and uppercase WebP");
        check(setFull(hwnd,true)&&full,"fullscreen WebP");
        const auto finiteStart=GetTickCount64();unsigned events=0;
        while(animationTimer&&GetTickCount64()-finiteStart<5000){
            if(PeekMessageW(&msg,hwnd,WM_TIMER,WM_TIMER,PM_REMOVE)){
                if(msg.wParam==animationTimer)++events;
                DispatchMessageW(&msg);
            }else Sleep(1);
        }
        const auto elapsed=GetTickCount64()-finiteStart;
        log<<"WebP real timer 2 plays: nominal_ms=140 elapsed_ms="<<elapsed<<" events="<<events<<std::endl;
        check(animation&&animation->finished()&&!animationTimer&&animation->index()==1&&animation->completed_plays()==2&&events==4,"finite two total plays and last frame");
        check(elapsed>=120&&elapsed<=4500,"finite wall-clock duration");
        check(setFull(hwnd,false)&&!full,"exit fullscreen");
        check(navigate(hwnd,1,true)&&fs::path(current)==bmp&&!animation&&!animationTimer,"WebP to BMP");
        check(navigate(hwnd,1,true)&&fs::path(current)==still&&!animation&&!animationTimer&&image.width==2&&image.height==2&&imageHasAlpha,"static alpha WebP");
        check(displayPixels()==std::vector<std::uint8_t>({10,20,30,128,10,20,30,128,10,20,30,128,10,20,30,128}),"static BGRA exact");
        check(verifyWebpPaint(),"static alpha normal exact");
        check(setFull(hwnd,true)&&full&&verifyWebpPaint(),"static alpha fullscreen exact");
        check(setFull(hwnd,false)&&!full,"leave static fullscreen");
        check(navigate(hwnd,1,true)&&fs::path(current)==single&&!animation&&!animationTimer&&image.width==6&&image.height==4,"single ANMF static");
        check(navigate(hwnd,1,true)&&fs::path(current)==gif&&!animation&&!animationTimer,"WebP to static GIF");
        check(load(hwnd,first.wstring(),true)&&animation&&animationTimer&&animation->index()==0&&displayPixels()==initial,"reopen resets");
        check(startSlide(hwnd)&&slideTimer&&slideTimer!=animationTimer,"independent slideshow timer");
        old=animationTimer;SendMessageW(hwnd,WM_TIMER,slideTimer,0);
        check(fs::path(current)==finite&&animation&&animationTimer&&animationTimer!=old&&animation->index()==0&&slideshow,"slideshow replaces WebP");
        SendMessageW(hwnd,WM_TIMER,old,0);check(animation->index()==0,"old timer ignored after replacement");
        stopSlide(hwnd);clearAnimation(hwnd);check(!animation&&!animationTimer&&!slideTimer,"cleanup");
        return 0;
    }catch(const std::exception&){clearAnimation(hwnd);stopSlide(hwnd);return 85;}
}
int inspectionGuiProbe(HWND hwnd,const fs::path& dir,const fs::path& report){
    using namespace cpv::inspection_detail;
    try{
        std::ofstream log(report);if(!log)return 110;
        auto check=[&](bool ok,const std::string& name){
            log<<name<<": "<<(ok?"PASS":"FAIL")<<"\n";log.flush();
            if(!ok)throw std::runtime_error(name);
        };
        using Matrix=std::map<std::string,std::map<std::string,std::string>>;
        auto read=[&](const wchar_t* name){
            Matrix rows;std::ifstream f(dir/name);std::string line;
            while(std::getline(f,line)){
                if(!line.empty()&&line.back()=='\r')line.pop_back();
                auto a=line.find('\t'),b=line.find('\t',a+1);
                if(a==std::string::npos||b==std::string::npos)throw std::runtime_error("bad manifest");
                if(!rows[line.substr(0,a)].emplace(line.substr(a+1,b-a-1),line.substr(b+1)).second)throw std::runtime_error("duplicate");
            }
            return rows;
        };
        auto expected=read(L"expect.tsv"),digests=read(L"gui-digests.tsv");
        check(expected.size()==25&&digests.size()==26,"same-run matrix size incl large BMP");
        POINT screen{};
        check(!inspectionPoint(hwnd,reinterpret_cast<WPARAM>(hwnd),-1,screen),"empty menu disabled");
        auto invoke=[&](bool sums,DialogProbe& probe){
            struct Guard{Guard(DialogProbe& p){activeProbe=&p;}~Guard(){activeProbe=nullptr;}} guard(probe);
            const bool ok=inspectCurrent(hwnd,sums,true);
            log<<(sums?"Checksums":"Properties")<<" dialog "<<(ok?"PASS":"FAIL")<<": "<<probe.diagnostics
                <<", polls="<<probe.polls<<", elapsedMs="<<probe.elapsedMs<<"\n";
            log.flush();
            return ok;
        };
        auto verify=[&](const std::wstring& text,const std::map<std::string,std::string>& e){
            std::map<std::wstring,std::wstring> rows;
            std::size_t pos=0;unsigned camera=0;bool inCamera=false;
            while(pos<text.size()){
                auto end=text.find(L"\r\n",pos);if(end==std::wstring::npos)return false;
                auto line=text.substr(pos,end-pos);pos=end+2;
                if(line==L"Camera information"){inCamera=true;continue;}
                auto sep=line.find(L": ");if(sep==std::wstring::npos)continue;
                if(!rows.emplace(line.substr(0,sep),line.substr(sep+2)).second)return false;
                if(inCamera)++camera;
            }
            for(const auto& [key,value]:e){
                if(key=="@camera_rows"){if(camera!=std::stoul(value)){log<<"camera rows expected "<<value<<" got "<<camera<<"\n";return false;}continue;}
                auto it=rows.find(wide(key));
                if(value=="@absent"){if(it!=rows.end()){log<<"unexpected field "<<key<<"\n";return false;}}
                else if(it==rows.end()||it->second!=wide(value)){
                    log<<"field "<<key<<" expected "<<value<<" actual ";
                    if(it==rows.end())log<<"@absent";
                    else for(auto c:it->second)log<<(c<128?static_cast<char>(c):'?');
                    log<<"\n";return false;
                }
            }
            return true;
        };
        unsigned cases=0;
        for(const auto& [name,e]:expected){
            const auto file=dir/fs::path(name);
            check(load(hwnd,file.wstring(),true),"load "+name);
            const auto path=current;auto snapshot=currentSnapshot;
            const auto dims=std::pair{originalDisplayWidth,originalDisplayHeight};
            auto view=viewRect(hwnd);
            POINT inside{view.right/2,view.bottom/2},outside{view.right/2,view.bottom+2};
            ClientToScreen(hwnd,&inside);ClientToScreen(hwnd,&outside);
            check(inspectionPoint(hwnd,reinterpret_cast<WPARAM>(hwnd),MAKELPARAM(inside.x,inside.y),screen)&&
                !inspectionPoint(hwnd,reinterpret_cast<WPARAM>(hwnd),MAKELPARAM(outside.x,outside.y),screen),"mouse viewport boundary "+name);
            // Explicitly rotate before inspecting. Original oriented dimensions
            // (before interactive rotation) must remain the qualified dimensions.
            rotate(hwnd,true);
            DialogProbe prop;prop.copy=true;
            const bool propDialog=invoke(false,prop);
            const bool propOracle=verify(prop.all,e);
            check(propDialog&&propOracle&&prop.all.find(L"File created: ")!=std::wstring::npos&&
                prop.all.find(L"File modified: ")!=std::wstring::npos&&prop.all.find(L"SHA256: ")==std::wstring::npos,"Properties + clipboard "+name);
            DialogProbe sums;sums.copy=true;
            const bool sumsDialog=invoke(true,sums);
            auto digestFields=digests.at(name);digestFields.erase("Exact bytes");
            const bool sumsOracle=verify(sums.all,digestFields);
            log<<"Checksums oracle "<<(sumsOracle?"PASS":"FAIL")<<", row count "<<sums.rowCount<<"\n";
            check(sumsDialog&&sumsOracle&&sums.rowCount==5,"Checksums + clipboard "+name);
            check(current==path&&currentSnapshot==snapshot&&std::pair{originalDisplayWidth,originalDisplayHeight}==dims&&
                cpv::snapshot_file(file)==*snapshot&&!inspectionActive,"source identity "+name);
            log<<"Dialog DPI "<<prop.dpi<<", rows "<<prop.rowCount<<", polls "<<prop.polls<<"/"<<sums.polls<<"\n";
            ++cases;
        }
        const auto big=dir/L"large-gui.bmp";
        check(load(hwnd,big.wstring(),true),"large decodable BMP");
        DialogProbe cancelled;cancelled.cancel=true;
        check(invoke(true,cancelled)&&cancelled.polls>0,"close during actual checksum worker checkpoint");
        DialogProbe full;full.copy=true;
        auto bigDigests=digests.at("large-gui.bmp");bigDigests.erase("Exact bytes");
        check(invoke(true,full)&&verify(full.all,bigDigests)&&full.rowCount==5&&full.polls>0,"large GUI checksum + independent values");
        log<<"Large GUI elapsed "<<full.elapsedMs<<" ms, UI polls "<<full.polls<<", close "<<cancelled.elapsedMs<<" ms\n";
        // Stale snapshot: change only a disposable copy, never the corpus.
        const auto temporary=report.parent_path()/L"inspection-stale.bmp";
        fs::copy_file(big,temporary,fs::copy_options::overwrite_existing);
        check(load(hwnd,temporary.wstring(),true),"load disposable stale fixture");
        {std::ofstream append(temporary,std::ios::binary|std::ios::app);append.put('x');if(!append)throw std::runtime_error("fixture change");}
        for(bool sums:{false,true}){
            DialogProbe stale;stale.expectError=true;
            check(invoke(sums,stale)&&stale.all.empty(),sums?"stale Checksums rejected":"stale Properties rejected");
        }
        fs::remove(temporary);
        check(cases==25,"25/25 actual-image GUI matrix");
        log<<"Inspection GUI qualification PASS\n";return 0;
    }catch(const std::exception& e){
        std::ofstream log(report,std::ios::app);log<<"Inspection GUI failure: "<<e.what()<<"\n";return 111;
    }
}
int visualProbe(HWND hwnd,const fs::path& dir){
    try{
        fs::create_directories(dir);
        std::ofstream log(dir/L"visual_report.txt");if(!log)return 31;
        auto fixture=dir/L"cpv-reference-fixture.bmp";
        saveBitmap(fixture,sampleImage());
        log<<"Main window creation: "<<creationStage<<"; error="<<creationError<<"\n";
        log<<"Tooltip initialization: "<<tooltipStage<<"; error="<<tooltipError<<"; index="<<tooltipIndex<<"; selected TOOLINFO size="<<tooltipInfoSize<<"\n";
        for(unsigned i=0;i<tooltipAttempts;++i)
            log<<"Tooltip attempt "<<i+1<<": cbSize="<<tooltipSizeAttempts[i]<<" registered="<<tooltipAttemptCounts[i]<<" error="<<tooltipAttemptErrors[i]<<"\n";
        if(!verifyFinalUi(hwnd,dir,fixture,log))return 41;
        if(!load(hwnd,fixture.wstring(),true))return 32;
        // Return to standard geometry before existing navigation/fullscreen checks.
        RECT initial{0,0,900,600};
        if(!AdjustWindowRectEx(&initial,static_cast<DWORD>(GetWindowLongPtrW(hwnd,GWL_STYLE)),TRUE,static_cast<DWORD>(GetWindowLongPtrW(hwnd,GWL_EXSTYLE)))||
           !SetWindowPos(hwnd,nullptr,0,0,initial.right-initial.left,initial.bottom-initial.top,SWP_NOZORDER|SWP_NOACTIVATE|SWP_NOMOVE))return 42;
        if(!verifyUiContract(hwnd,log)){log<<"UI contract FAIL\n";return 38;}
        if(!verifyBufferedInteraction(hwnd,fixture,log)){log<<"Buffered interaction FAIL\n";return 43;}
        if(!verifyDocumentZoom(hwnd,fixture,log)){log<<"PDF viewport FAIL\n";return 46;}
        if(!verifyZoomNavigation(hwnd,dir,fixture,log)){log<<"Zoom/navigation FAIL\n";return 39;}
        if(!verifyAnchoredZoom(hwnd,fixture,log)){log<<"Anchored zoom FAIL\n";return 44;}
        if(!verifyRcZoom(hwnd,dir,fixture,log)){log<<"RC zoom FAIL\n";return 45;}
        if(!verifyFullscreenSlideshow(hwnd,dir,fixture,log)){log<<"Fullscreen/slideshow FAIL\n";return 40;}
        for(int d:{96,120}){
            dpi=d;RECT wanted{0,0,px(900),px(600)};
            if(!AdjustWindowRectEx(&wanted,static_cast<DWORD>(GetWindowLongPtrW(hwnd,GWL_STYLE)),TRUE,static_cast<DWORD>(GetWindowLongPtrW(hwnd,GWL_EXSTYLE))))return 33;
            if(!SetWindowPos(hwnd,nullptr,0,0,wanted.right-wanted.left,wanted.bottom-wanted.top,SWP_NOZORDER|SWP_NOACTIVATE|SWP_NOMOVE))return 34;
            layout(hwnd);
            auto p=panelRect(hwnd);log<<"DPI "<<dpi<<" panel "<<p.left<<","<<p.top<<","<<p.right<<","<<p.bottom<<"\n";
            std::array<cpv::Image,4> renders;
            constexpr const wchar_t* names[]={L"normal",L"disabled",L"hover",L"pressed"};
            for(unsigned mode=0;mode<4;++mode){
                renders[mode]=captureClient(hwnd,mode,log);
                saveBitmap(dir/(L"viewer-"+std::to_wstring(d)+L"-"+names[mode]+L".bmp"),renders[mode]);
            }
            for(unsigned i=0;i<4;++i)for(unsigned j=i+1;j<4;++j)if(renders[i].pixels==renders[j].pixels)return 35;
            log<<"Viewer DPI "<<d<<": four distinct rendered states PASS\n";
        }
        log<<"Visual probe: 8/8 client render captures PASS; no pixel parity claim\n";return log?0:36;
    }catch(const std::exception&){return 37;}
}
#endif
}
#ifdef CPV_PACK_PROBE
int verifyEmbeddedAssets(const wchar_t* source) noexcept;
#endif
#ifdef CPV_VIEWER_DIAGNOSTIC
int run_diagnostic(HINSTANCE,int);
#endif
int WINAPI wWinMain(HINSTANCE inst,HINSTANCE,PWSTR commandLine,int show) {
#ifdef CPV_VIEWER_DIAGNOSTIC
    if(commandLine&&lstrcmpW(commandLine,L"--diagnostic")==0)return run_diagnostic(inst,show);
#endif
#ifdef CPV_PACK_PROBE
    int probeCount=0;auto probeArgs=CommandLineToArgvW(GetCommandLineW(),&probeCount);
    if(!probeArgs)return 20;
    if(probeCount==3 && lstrcmpW(probeArgs[1],L"--verify-embedded")==0){
        const int result=verifyEmbeddedAssets(probeArgs[2]);LocalFree(probeArgs);return result;
    }
    LocalFree(probeArgs);
    // Normal invocation retains the same viewer UI for comparable linking.
#endif
#ifdef CPV_EMBEDDED_GRAPHICS
    int checkCount=0;auto checkArgs=CommandLineToArgvW(GetCommandLineW(),&checkCount);
    if(!checkArgs)return 20;
    const bool verify=checkCount==2&&lstrcmpW(checkArgs[1],L"--verify-graphics")==0;
    LocalFree(checkArgs);
    if(verify){
        try{
            cpv::controls::verify();
            return 0;
        }catch(...){return 23;}
    }
#endif
    cpv::ui::enable_dpi();
#ifdef CPV_EMBEDDED_GRAPHICS
    INITCOMMONCONTROLSEX icc{sizeof(icc),ICC_WIN95_CLASSES};
    if(!InitCommonControlsEx(&icc))return 5;
#endif
    WNDCLASSW wc{};wc.lpfnWndProc=proc;wc.hInstance=inst;wc.lpszClassName=L"CPVNativeWindow";wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);
    #ifdef CPV_HAS_APP_ICON
    wc.hIcon=LoadIconW(inst,MAKEINTRESOURCEW(101));
    if(!wc.hIcon)return 4;
#else
    wc.hIcon=LoadIconW(nullptr,IDI_APPLICATION);
#endif
    wc.hbrBackground=nullptr; // no separate window-class background erase
    if(!RegisterClassW(&wc)) return 1;
    const int startDpi=std::max(96,int(cpv::ui::dpi_for(nullptr)));
    HWND hwnd=CreateWindowW(wc.lpszClassName,app,WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN,CW_USEDEFAULT,CW_USEDEFAULT,
        MulDiv(900,startDpi,96),MulDiv(650,startDpi,96),nullptr,nullptr,inst,nullptr);
    if(!hwnd){
#ifdef CPV_VISUAL_PROBE
        const auto err=GetLastError();
        int argc=0;auto argv=CommandLineToArgvW(GetCommandLineW(),&argc);
        if(argv&&argc==3){
            try{
                auto dir=fs::absolute(argv[1]);fs::create_directories(dir);
                std::ofstream log(dir/L"visual_report.txt");
                log<<"CreateWindowW failed: "<<err<<"; stage="<<creationStage<<"; stage error="<<creationError<<"; control index="<<creationIndex<<"\n";
            }catch(...){}
        }
        if(argv)LocalFree(argv);
#endif
        return 2;
    }
#ifdef CPV_EMBEDDED_GRAPHICS
    cpv::ui::keepInWorkArea(hwnd);
    // Never make the main window dependent on an optional popup.
    // CI still requires all seven tool registrations to succeed.
    if(!createTooltips(hwnd))OutputDebugStringW(L"CPV: tooltip initialization failed; main viewer remains available.\n");
#endif
#ifdef CPV_VISUAL_PROBE
    int probeArgc=0;auto probeArgv=CommandLineToArgvW(GetCommandLineW(),&probeArgc);
    if(!probeArgv)return 30;
    int resultProbe=30;
    if(probeArgc==4&&lstrcmpW(probeArgv[1],L"--inspection-gui")==0)
        resultProbe=inspectionGuiProbe(hwnd,fs::absolute(probeArgv[2]),fs::absolute(probeArgv[3]));
    else if(probeArgc==4&&lstrcmpW(probeArgv[1],L"--readonly")==0)
        resultProbe=readOnlyProbe(hwnd,fs::absolute(probeArgv[2]),fs::absolute(probeArgv[3]));
    else if(probeArgc==4&&lstrcmpW(probeArgv[1],L"--readonly-acl")==0)
        resultProbe=readOnlyProbe(hwnd,fs::absolute(probeArgv[2]),fs::absolute(probeArgv[3]),true);
    else if(probeArgc==4&&lstrcmpW(probeArgv[1],L"--access-control")==0)
        resultProbe=accessProbe(fs::absolute(probeArgv[2]),fs::absolute(probeArgv[3]));
    else if(probeArgc==4&&lstrcmpW(probeArgv[1],L"--access-control-jpeg")==0)
        resultProbe=accessProbe(fs::absolute(probeArgv[2]),fs::absolute(probeArgv[3]),true);
    else if(probeArgc==4&&lstrcmpW(probeArgv[1],L"--readonly-jpeg")==0)
        resultProbe=readOnlyProbe(hwnd,fs::absolute(probeArgv[2]),fs::absolute(probeArgv[3]),false,true);
    else if(probeArgc==4&&lstrcmpW(probeArgv[1],L"--readonly-jpeg-acl")==0)
        resultProbe=readOnlyProbe(hwnd,fs::absolute(probeArgv[2]),fs::absolute(probeArgv[3]),true,true);
    else if(probeArgc==4&&lstrcmpW(probeArgv[1],L"--readonly-progressive")==0)
        resultProbe=readOnlyProbe(hwnd,fs::absolute(probeArgv[2]),fs::absolute(probeArgv[3]),false,true,true);
    else if(probeArgc==4&&lstrcmpW(probeArgv[1],L"--readonly-progressive-acl")==0)
        resultProbe=readOnlyProbe(hwnd,fs::absolute(probeArgv[2]),fs::absolute(probeArgv[3]),true,true,true);
    else if(probeArgc==4&&lstrcmpW(probeArgv[1],L"--readonly-multiscan")==0)
        resultProbe=readOnlyProbe(hwnd,fs::absolute(probeArgv[2]),fs::absolute(probeArgv[3]),false,true,false,true);
    else if(probeArgc==4&&lstrcmpW(probeArgv[1],L"--readonly-multiscan-acl")==0)
        resultProbe=readOnlyProbe(hwnd,fs::absolute(probeArgv[2]),fs::absolute(probeArgv[3]),true,true,false,true);
    else if(probeArgc==4&&lstrcmpW(probeArgv[1],L"--readonly-cmyk")==0)
        resultProbe=readOnlyProbe(hwnd,fs::absolute(probeArgv[2]),fs::absolute(probeArgv[3]),false,true,false,false,true);
    else if(probeArgc==4&&lstrcmpW(probeArgv[1],L"--readonly-cmyk-acl")==0)
        resultProbe=readOnlyProbe(hwnd,fs::absolute(probeArgv[2]),fs::absolute(probeArgv[3]),true,true,false,false,true);
    else if(probeArgc==4&&lstrcmpW(probeArgv[1],L"--access-control-png")==0)
        resultProbe=accessProbe(fs::absolute(probeArgv[2]),fs::absolute(probeArgv[3]),false,true);
    else if(probeArgc==4&&lstrcmpW(probeArgv[1],L"--readonly-png")==0)
        resultProbe=readOnlyProbe(hwnd,fs::absolute(probeArgv[2]),fs::absolute(probeArgv[3]),false,false,false,false,false,true);
    else if(probeArgc==4&&lstrcmpW(probeArgv[1],L"--readonly-png-acl")==0)
        resultProbe=readOnlyProbe(hwnd,fs::absolute(probeArgv[2]),fs::absolute(probeArgv[3]),true,false,false,false,false,true);
    else if(probeArgc==4&&lstrcmpW(probeArgv[1],L"--readonly-apng")==0)
        resultProbe=apngGuiProbe(hwnd,fs::absolute(probeArgv[2]),fs::absolute(probeArgv[3]),false);
    else if(probeArgc==4&&lstrcmpW(probeArgv[1],L"--readonly-apng-acl")==0)
        resultProbe=apngGuiProbe(hwnd,fs::absolute(probeArgv[2]),fs::absolute(probeArgv[3]),true);
    else if(probeArgc==4&&lstrcmpW(probeArgv[1],L"--access-control-gif")==0)
        resultProbe=accessProbe(fs::absolute(probeArgv[2]),fs::absolute(probeArgv[3]),false,false,true);
    else if(probeArgc==4&&lstrcmpW(probeArgv[1],L"--readonly-gif")==0)
        resultProbe=gifGuiProbe(hwnd,fs::absolute(probeArgv[2]),fs::absolute(probeArgv[3]),false);
    else if(probeArgc==4&&lstrcmpW(probeArgv[1],L"--readonly-gif-acl")==0)
        resultProbe=gifGuiProbe(hwnd,fs::absolute(probeArgv[2]),fs::absolute(probeArgv[3]),true);
    else if(probeArgc==4&&lstrcmpW(probeArgv[1],L"--access-control-avif")==0)
        resultProbe=accessProbe(fs::absolute(probeArgv[2]),fs::absolute(probeArgv[3]),false,false,false,false,false,false,true);
    else if(probeArgc==4&&lstrcmpW(probeArgv[1],L"--readonly-avif")==0)
        resultProbe=heifGuiProbe(hwnd,fs::absolute(probeArgv[2]),fs::absolute(probeArgv[3]),false,true);
    else if(probeArgc==4&&lstrcmpW(probeArgv[1],L"--readonly-avif-acl")==0)
        resultProbe=heifGuiProbe(hwnd,fs::absolute(probeArgv[2]),fs::absolute(probeArgv[3]),true,true);
    else if(probeArgc==4&&lstrcmpW(probeArgv[1],L"--access-control-heif")==0)
        resultProbe=accessProbe(fs::absolute(probeArgv[2]),fs::absolute(probeArgv[3]),false,false,false,false,false,true);
    else if(probeArgc==4&&lstrcmpW(probeArgv[1],L"--readonly-heif")==0)
        resultProbe=heifGuiProbe(hwnd,fs::absolute(probeArgv[2]),fs::absolute(probeArgv[3]),false);
    else if(probeArgc==4&&lstrcmpW(probeArgv[1],L"--readonly-heif-acl")==0)
        resultProbe=heifGuiProbe(hwnd,fs::absolute(probeArgv[2]),fs::absolute(probeArgv[3]),true);
    else if(probeArgc==4&&lstrcmpW(probeArgv[1],L"--access-control-webp")==0)
        resultProbe=accessProbe(fs::absolute(probeArgv[2]),fs::absolute(probeArgv[3]),false,false,false,false,true);
    else if(probeArgc==4&&lstrcmpW(probeArgv[1],L"--readonly-webp")==0)
        resultProbe=webpGuiProbe(hwnd,fs::absolute(probeArgv[2]),fs::absolute(probeArgv[3]),false);
    else if(probeArgc==4&&lstrcmpW(probeArgv[1],L"--readonly-webp-acl")==0)
        resultProbe=webpGuiProbe(hwnd,fs::absolute(probeArgv[2]),fs::absolute(probeArgv[3]),true);
    else if(probeArgc==4&&lstrcmpW(probeArgv[1],L"--access-control-tiff")==0)
        resultProbe=accessProbe(fs::absolute(probeArgv[2]),fs::absolute(probeArgv[3]),false,false,false,true);
    else if(probeArgc==4&&lstrcmpW(probeArgv[1],L"--readonly-tiff")==0)
        resultProbe=readOnlyProbe(hwnd,fs::absolute(probeArgv[2]),fs::absolute(probeArgv[3]),false,false,false,false,false,false,true);
    else if(probeArgc==4&&lstrcmpW(probeArgv[1],L"--readonly-tiff-acl")==0)
        resultProbe=readOnlyProbe(hwnd,fs::absolute(probeArgv[2]),fs::absolute(probeArgv[3]),true,false,false,false,false,false,true);
    else if(probeArgc==2 && lstrcmpW(probeArgv[1],L"--p9-window-icons")==0)
        resultProbe=checkViewerWindowIcons(hwnd);
    else if(probeArgc==2)resultProbe=visualProbe(hwnd,fs::absolute(probeArgv[1]));
    LocalFree(probeArgv);DestroyWindow(hwnd);return resultProbe;
#endif
    // Keep the one bounded update-cleanup task alive through the normal UI.
    std::unique_ptr<cpv::install::ViewerCleanupSession> cleanup_session;
    // Start maximized; preserve the normal menu/toolbar and explicit fullscreen command.
    int count=0; auto args=CommandLineToArgvW(GetCommandLineW(),&count);
    paintingStartup=args&&count>1;
    ShowWindow(hwnd,SW_SHOWMAXIMIZED);
    // Maximizing moves the owner-drawn buttons out of the initial client
    // area. Repaint their old bounds before synchronous startup I/O.
    RedrawWindow(hwnd,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN|RDW_UPDATENOW);
    paintingStartup=false;
    if(args){
        if(count>1&&std::wstring_view(args[1])==cpv::install::viewer_cleanup_switch){
            try{
                const std::vector<std::wstring> startup_arguments(args+1,args+count);
                const auto request=cpv::install::parse_viewer_cleanup_arguments(startup_arguments);
                if(!request)throw std::runtime_error("Invalid update cleanup startup.");
                cleanup_session=cpv::install::begin_viewer_cleanup(*request);
                if(!request->reopen.empty())load(hwnd,request->reopen);
            }catch(...){LocalFree(args);DestroyWindow(hwnd);return 6;}
        }else{
#ifdef CPV_EMBEDDED_GRAPHICS
            if(count==2&&lstrcmpW(args[1],L"--graphics-preview")==0)showGraphic(hwnd,0);else
#endif
            if(count>1)load(hwnd,args[1]);
        }
        // A cleanup launch without a photo still needs the empty-window hint.
        if(count>1&&!image.width&&!openError)invalidateView(hwnd);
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
        if(zoomInput||GetWindowLongPtrW(msg.hwnd,GWLP_WNDPROC)==reinterpret_cast<LONG_PTR>(cpv::hdr_window::proc)||!TranslateAcceleratorW(hwnd,acc,&msg)){TranslateMessage(&msg);DispatchMessageW(&msg);}
    }
    if(acc) DestroyAcceleratorTable(acc);
    return result<0?3:static_cast<int>(msg.wParam);
}
