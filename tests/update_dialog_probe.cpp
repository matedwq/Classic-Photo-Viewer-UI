#include "update_test.hpp"
#include "install_payload.hpp"
#include "file_checksums.hpp"
#include "version.hpp"
#include <shellapi.h>
#include <shlobj.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstring>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <set>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

namespace {
namespace fs=std::filesystem;
using namespace cpv::update;
namespace ids=cpv::update::test;
unsigned checks=0,owner_closes=0;
std::string last_failure;
void require(bool condition,const char* name){++checks;if(!condition){if(last_failure.empty())last_failure=name;throw std::runtime_error(name);}}
std::wstring text(HWND dlg,int id){wchar_t value[1024]{};GetDlgItemTextW(dlg,id,value,1024);return value;}
bool has_visible_style(HWND window){return window&&(GetWindowLongPtrW(window,GWL_STYLE)&WS_VISIBLE)!=0;}
void click(HWND dlg,int id){SendMessageW(dlg,WM_COMMAND,MAKEWPARAM(id,BN_CLICKED),reinterpret_cast<LPARAM>(GetDlgItem(dlg,id)));}
void messages(){MSG message{};while(PeekMessageW(&message,nullptr,0,0,PM_REMOVE)){TranslateMessage(&message);DispatchMessageW(&message);}}
void drain(){const auto end=GetTickCount64()+5000;while(ids::worker_active()&&GetTickCount64()<end){messages();Sleep(5);}require(!ids::worker_active(),"cancelled worker drained without a stale window callback");messages();}
LRESULT CALLBACK owner_proc(HWND window,UINT message,WPARAM wp,LPARAM lp){if(message==WM_CLOSE){++owner_closes;return 0;}return DefWindowProcW(window,message,wp,lp);}
std::vector<std::uint8_t> load(const fs::path& path){
    std::ifstream input(path,std::ios::binary|std::ios::ate);if(!input)throw std::runtime_error("missing native Setup test fixture");const auto size=input.tellg();
    require(size>=512&&static_cast<std::uint64_t>(size)<=max_setup_bytes,"bounded native Setup fixture");std::vector<std::uint8_t> bytes(static_cast<std::size_t>(size));input.seekg(0);input.read(reinterpret_cast<char*>(bytes.data()),static_cast<std::streamsize>(bytes.size()));require(static_cast<bool>(input),"read complete test fixture");return bytes;
}
fs::path staging_root(){
    wchar_t local[MAX_PATH]{};if(FAILED(SHGetFolderPathW(nullptr,CSIDL_LOCAL_APPDATA,nullptr,SHGFP_TYPE_CURRENT,local)))throw std::runtime_error("local appdata unavailable");
    return fs::path(local);
}
std::set<std::wstring> staging_directories(){
    std::set<std::wstring> result;for(const auto& entry:fs::directory_iterator(staging_root())){const auto name=entry.path().filename().native();if(name.starts_with(L"ClassicPhotoViewer.Update."))result.insert(name);}return result;
}
void verify_staging(const std::set<std::wstring>& expected,const fs::path& output,const char* label){
    require(!ids::worker_active(),"staging assertion runs only after worker ownership is released");
    const auto actual=staging_directories();std::ofstream trace(output/L"staging.txt",std::ios::app);
    trace<<"case="<<label<<" expected="<<expected.size()<<" actual="<<actual.size()<<'\n';
    const auto cleanup=ids::take_cleanup_trace();
    std::multiset<std::uintptr_t> constructed,destroyed;
    bool failed_setup_released=true;
    for(const auto& event:cleanup.events){
        const auto path=fs::path(event.path).u8string();
        trace<<"cleanup="<<event.operation<<" success="<<event.success<<" error="<<event.error<<" handle="<<event.handle<<" flags="<<event.flags<<" object="<<event.object<<" owners="<<event.owners<<" path=";
        trace.write(reinterpret_cast<const char*>(path.data()),static_cast<std::streamsize>(path.size()));trace<<'\n';
        if(event.operation=="VerifiedSetup.construct")constructed.insert(event.object);
        if(event.operation=="VerifiedSetup.begin")destroyed.insert(event.object);
        if(event.operation=="Job.setup.failed.released")failed_setup_released&=event.success&&event.owners==0;
    }
    trace<<"cleanup_overflow="<<cleanup.overflow<<'\n';
    if(actual!=expected){
        for(const auto& name:expected)trace<<"before="<<std::string(name.begin(),name.end())<<'\n';
        for(const auto& name:actual)trace<<"after="<<std::string(name.begin(),name.end())<<'\n';
        for(const auto& name:actual)if(!expected.contains(name)){
            const auto directory=staging_root()/name;const auto attributes=GetFileAttributesW(directory.c_str());
            trace<<"added="<<std::string(name.begin(),name.end())<<" attributes="<<attributes<<'\n';
            if(attributes==INVALID_FILE_ATTRIBUTES||(attributes&FILE_ATTRIBUTE_REPARSE_POINT)||!(attributes&FILE_ATTRIBUTE_DIRECTORY))continue;
            std::error_code error;unsigned count=0;
            for(fs::directory_iterator it(directory,error),end;!error&&it!=end&&count<16;it.increment(error),++count){
                WIN32_FILE_ATTRIBUTE_DATA data{};const auto path=it->path();const auto file=path.filename().native();
                const bool found=GetFileAttributesExW(path.c_str(),GetFileExInfoStandard,&data)!=FALSE;const DWORD query_error=found?ERROR_SUCCESS:GetLastError();
                trace<<"  file="<<std::string(file.begin(),file.end())<<" attributes="<<data.dwFileAttributes<<" bytes="<<((std::uint64_t(data.nFileSizeHigh)<<32)|data.nFileSizeLow)<<" query_error="<<query_error<<'\n';
            }
            if(error)trace<<"  enumeration_error="<<error.value()<<'\n';
        }
    }
    require(static_cast<bool>(trace),"save exact staging set evidence");
    require(!cleanup.overflow,"bounded cleanup diagnostics preserve every native observation");
    require(constructed==destroyed,"every created staging owner is destroyed before the worker becomes idle");
    require(failed_setup_released,"failed download releases its last staging owner before completion");
    const auto message=std::string("staging directory set restored after ")+label;
    require(actual==expected,message.c_str());
}
struct Shot {
    int width{},height{};std::vector<std::uint8_t> pixels;
};
void print_native(HWND window,HDC dc,const RECT& root,unsigned depth=0){
    require(depth<16,"bounded native capture child hierarchy");
    RECT outer{},client{};POINT origin{};
    require(GetWindowRect(window,&outer)&&GetClientRect(window,&client)&&ClientToScreen(window,&origin),"native print window and client coordinates");
    const int saved=SaveDC(dc);require(saved!=0,"save native print device context");
    SetViewportOrgEx(dc,outer.left-root.left,outer.top-root.top,nullptr);
    IntersectClipRect(dc,0,0,outer.right-outer.left,outer.bottom-outer.top);
    // Ask the actual window procedure for its nonclient frame. Unlike
    // PrintWindow, these synchronous messages do not require a desktop
    // compositor surface, which is absent on the Windows service runner.
    const int frame=SaveDC(dc);require(frame!=0,"save native frame device context");
    SendMessageW(window,WM_PRINT,reinterpret_cast<WPARAM>(dc),PRF_NONCLIENT);
    require(RestoreDC(dc,frame)!=FALSE,"restore native frame device context");
    SetViewportOrgEx(dc,origin.x-root.left,origin.y-root.top,nullptr);
    IntersectClipRect(dc,0,0,client.right,client.bottom);
    SendMessageW(window,WM_ERASEBKGND,reinterpret_cast<WPARAM>(dc),0);
    SendMessageW(window,WM_PRINTCLIENT,reinterpret_cast<WPARAM>(dc),PRF_CLIENT|PRF_ERASEBKGND);
    require(RestoreDC(dc,saved)!=FALSE,"restore native print device context");
    // Native Edit/Button/Static procedures also issue the real parent
    // WM_CTLCOLOR/WM_DRAWITEM callbacks. No control is drawn by this probe.
    const auto first=GetWindow(window,GW_CHILD);
    for(auto child=first?GetWindow(first,GW_HWNDLAST):nullptr;child;child=GetWindow(child,GW_HWNDPREV))
        // IsWindowVisible also tests hidden desktop/ancestor windows. Offscreen
        // rendering must respect this real control's own ShowWindow state.
        if(has_visible_style(child))print_native(child,dc,root,depth+1);
}
Shot capture(HWND window,const fs::path& path){
    RedrawWindow(window,nullptr,nullptr,RDW_INVALIDATE|RDW_UPDATENOW|RDW_ALLCHILDREN);
    RECT bounds{};require(GetWindowRect(window,&bounds)!=FALSE,"capture native dialog bounds");Shot result;result.width=static_cast<int>(bounds.right-bounds.left);result.height=static_cast<int>(bounds.bottom-bounds.top);
    require(result.width>100&&result.width<3000&&result.height>100&&result.height<3000,"bounded native dialog dimensions");
    const auto dc=CreateCompatibleDC(nullptr);BITMAPINFO info{};info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);info.bmiHeader.biWidth=result.width;info.bmiHeader.biHeight=result.height;info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;info.bmiHeader.biCompression=BI_RGB;
    void* pixels=nullptr;const auto bitmap=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&pixels,nullptr,0);require(dc&&bitmap&&pixels,"native capture DIB allocation");const auto old=SelectObject(dc,bitmap);require(old&&old!=HGDI_ERROR,"select native capture DIB");
    std::memset(pixels,0,static_cast<std::size_t>(result.width)*result.height*4);
    print_native(window,dc,bounds);
    // CreateDIBSection requires synchronization before reading its shared
    // memory directly; native window procedures can batch GDI drawing.
    const bool flushed=GdiFlush()!=FALSE;
    result.pixels.resize(static_cast<std::size_t>(result.width)*result.height*4);std::memcpy(result.pixels.data(),pixels,result.pixels.size());SelectObject(dc,old);DeleteObject(bitmap);DeleteDC(dc);
    for(std::size_t i=3;i<result.pixels.size();i+=4)result.pixels[i]=255;
    BITMAPFILEHEADER header{};header.bfType=0x4d42;header.bfOffBits=sizeof(header)+sizeof(BITMAPINFOHEADER);header.bfSize=header.bfOffBits+static_cast<DWORD>(result.pixels.size());
    std::ofstream output(path,std::ios::binary);output.write(reinterpret_cast<const char*>(&header),sizeof(header));output.write(reinterpret_cast<const char*>(&info.bmiHeader),sizeof(info.bmiHeader));output.write(reinterpret_cast<const char*>(result.pixels.data()),static_cast<std::streamsize>(result.pixels.size()));require(static_cast<bool>(output),"save real native dialog capture");
    require(flushed,"GDI completed native dialog capture before DIB read");
    bool rendered=false;for(std::size_t i=0;i<result.pixels.size();i+=4)rendered|=result.pixels[i]!=0||result.pixels[i+1]!=0||result.pixels[i+2]!=0;
    require(rendered,"native dialog capture contains rendered RGB pixels rather than a blank black DIB");return result;
}
std::vector<std::uint8_t> region(const Shot& shot,HWND dlg,HWND child){
    RECT outer{},inner{};GetWindowRect(dlg,&outer);GetWindowRect(child,&inner);std::vector<std::uint8_t> result;
    for(int y=static_cast<int>(inner.top-outer.top);y<inner.bottom-outer.top;++y)for(int x=static_cast<int>(inner.left-outer.left);x<inner.right-outer.left;++x){
        require(x>=0&&y>=0&&x<shot.width&&y<shot.height,"indicator lies inside native capture");const auto at=(static_cast<std::size_t>(shot.height-y-1)*shot.width+x)*4;result.insert(result.end(),shot.pixels.begin()+static_cast<std::ptrdiff_t>(at),shot.pixels.begin()+static_cast<std::ptrdiff_t>(at+3));
    }return result;
}
void native_state(HWND dlg,HWND owner,const fs::path& path){
    RECT client{},expected{0,0,285,205},url_client{};GetClientRect(dlg,&client);MapDialogRect(dlg,&expected);
    const auto url=GetDlgItem(dlg,ids::url);GetClientRect(url,&url_client);
    LOGFONTW font{},bold{};GetObjectW(reinterpret_cast<HFONT>(SendMessageW(dlg,WM_GETFONT,0,0)),sizeof(font),&font);GetObjectW(reinterpret_cast<HFONT>(SendMessageW(url,WM_GETFONT,0,0)),sizeof(bold),&bold);
    const std::wstring font_name(font.lfFaceName);
    const auto last=SendMessageW(url,EM_POSFROMCHAR,static_cast<WPARAM>(text(dlg,ids::url).size()-1),0);
    const auto desktop=GetDesktopWindow();const auto station=GetProcessWindowStation();const auto thread_desktop=GetThreadDesktop(GetCurrentThreadId());
    USEROBJECTFLAGS station_flags{};DWORD station_needed=0;const bool have_station_flags=GetUserObjectInformationW(station,UOI_FLAGS,&station_flags,sizeof(station_flags),&station_needed)!=FALSE;
    STARTUPINFOW startup{};startup.cb=sizeof(startup);GetStartupInfoW(&startup);
    DWORD session=DWORD(-1);ProcessIdToSessionId(GetCurrentProcessId(),&session);
    auto object_name=[](HANDLE object){wchar_t name[256]{};DWORD needed=0;if(!GetUserObjectInformationW(object,UOI_NAME,name,sizeof(name),&needed))return std::string("unavailable:")+std::to_string(GetLastError());const std::wstring value(name);return std::string(value.begin(),value.end());};
    std::ofstream output(path);output<<"owner_enabled="<<IsWindowEnabled(owner)<<"\nowner_visible="<<IsWindowVisible(owner)<<"\nowner_style="<<GetWindowLongPtrW(owner,GWL_STYLE)
        <<"\ndialog_visible="<<IsWindowVisible(dlg)<<"\ndialog_style="<<GetWindowLongPtrW(dlg,GWL_STYLE)<<"\ndialog_own_visible="<<((GetWindowLongPtrW(dlg,GWL_STYLE)&WS_VISIBLE)!=0)
        <<"\ndesktop_visible="<<IsWindowVisible(desktop)<<"\ndesktop_style="<<GetWindowLongPtrW(desktop,GWL_STYLE)<<"\ndesktop_own_visible="<<((GetWindowLongPtrW(desktop,GWL_STYLE)&WS_VISIBLE)!=0)
        <<"\nwindow_station="<<object_name(station)<<"\nwindow_station_flags_available="<<have_station_flags<<"\nwindow_station_flags="<<station_flags.dwFlags<<"\nwindow_station_visible="<<(have_station_flags&&(station_flags.dwFlags&WSF_VISIBLE)!=0)
        <<"\nthread_desktop="<<object_name(thread_desktop)<<"\nsession="<<session<<"\nstartup_flags="<<startup.dwFlags<<"\nstartup_show="<<startup.wShowWindow
        <<"\nclient="<<client.right<<','<<client.bottom<<"\nexpected_dlu="<<expected.right<<','<<expected.bottom
        <<"\nfont="<<std::string(font_name.begin(),font_name.end())<<"\nfont_height="<<font.lfHeight
        <<"\nurl_style="<<GetWindowLongPtrW(url,GWL_STYLE)<<"\nurl_extended="<<GetWindowLongPtrW(url,GWL_EXSTYLE)
        <<"\nurl_client="<<url_client.right<<','<<url_client.bottom<<"\nurl_last="<<static_cast<short>(LOWORD(last))<<','<<static_cast<short>(HIWORD(last))
        <<"\nurl_font_height="<<bold.lfHeight<<"\nurl_font_weight="<<bold.lfWeight<<"\nfocus_id="<<GetDlgCtrlID(GetFocus())<<'\n';
    for(auto child=GetWindow(dlg,GW_CHILD);child;child=GetWindow(child,GW_HWNDNEXT)){
        wchar_t cls[64]{};GetClassNameW(child,cls,64);const std::wstring name(cls);RECT bounds{};GetWindowRect(child,&bounds);
        output<<"child="<<GetDlgCtrlID(child)<<",class="<<std::string(name.begin(),name.end())<<",style="<<GetWindowLongPtrW(child,GWL_STYLE)
            <<",own_visible="<<((GetWindowLongPtrW(child,GWL_STYLE)&WS_VISIBLE)!=0)<<",effective_visible="<<IsWindowVisible(child)
            <<",rect="<<bounds.left<<','<<bounds.top<<','<<bounds.right<<','<<bounds.bottom<<'\n';
    }
}
void verify_common(HWND dlg,HWND owner){
    require(!IsWindowEnabled(owner),"Update is modal and disables the viewer");
    require(has_visible_style(dlg),"native dialog manager shows the Update dialog independently of desktop visibility");
    RECT client{},expected{0,0,285,205};GetClientRect(dlg,&client);MapDialogRect(dlg,&expected);require(client.right==expected.right&&client.bottom==expected.bottom,"native client is exactly 285x205 DLU");
    const auto font=reinterpret_cast<HFONT>(SendMessageW(dlg,WM_GETFONT,0,0));LOGFONTW logical{};require(GetObjectW(font,sizeof(logical),&logical)!=0&&std::wstring(logical.lfFaceName)==L"Segoe UI","native Segoe UI dialog font");
    require(text(dlg,ids::version)==L"Version "+std::wstring(cpv::version_text)+L"\r\n"+cpv::build_text,"header remains the running version and AMD64 build");
    require(text(dlg,IDCANCEL)==L"Close","fixed Close caption");
    const auto url=GetDlgItem(dlg,ids::url);const auto style=GetWindowLongPtrW(url,GWL_STYLE),extended=GetWindowLongPtrW(url,GWL_EXSTYLE);
    wchar_t cls[64]{};GetClassNameW(url,cls,64);require(std::wstring(cls)==L"Edit"&&(style&ES_READONLY)&&!(style&WS_BORDER)&&!(extended&WS_EX_CLIENTEDGE),"URL is selectable read-only native EDIT without field border");
    require((style&ES_MULTILINE)&&!(style&(WS_HSCROLL|WS_VSCROLL|ES_AUTOHSCROLL)),"URL wraps without hidden horizontal overflow");
    LOGFONTW bold{};require(GetObjectW(reinterpret_cast<HFONT>(SendMessageW(url,WM_GETFONT,0,0)),sizeof(bold),&bold)!=0&&bold.lfWeight==FW_BOLD&&!bold.lfUnderline,"URL uses bold text without underline");
    const auto dc=GetDC(url);const auto brush=SendMessageW(dlg,WM_CTLCOLORSTATIC,reinterpret_cast<WPARAM>(dc),reinterpret_cast<LPARAM>(url));
    require(GetTextColor(dc)==RGB(0,0,128)&&GetBkColor(dc)==GetSysColor(COLOR_3DFACE)&&brush==reinterpret_cast<LRESULT>(GetSysColorBrush(COLOR_3DFACE)),"URL navy text painted directly on dialog background");ReleaseDC(url,dc);
    require(text(dlg,ids::url)==L"https://github.com/matedwq/Classic-Photo-Viewer-UI","exact repository URL");
    RECT url_rect{},copy_rect{},url_client{};GetWindowRect(url,&url_rect);GetWindowRect(GetDlgItem(dlg,ids::copy),&copy_rect);GetClientRect(url,&url_client);
    require(copy_rect.left>url_rect.right&&text(dlg,ids::copy)==L"Copy","Copy sits to the right of the repository URL");
    const auto last=SendMessageW(url,EM_POSFROMCHAR,static_cast<WPARAM>(text(dlg,ids::url).size()-1),0);
    require(last!=-1&&static_cast<short>(LOWORD(last))>=0&&static_cast<short>(LOWORD(last))<url_client.right&&static_cast<short>(HIWORD(last))>=0&&static_cast<short>(HIWORD(last))+std::abs(bold.lfHeight)<=url_client.bottom,"full repository URL including its last character is visible");
    require(!has_visible_style(GetDlgItem(dlg,ids::status)),"no added normal helper or percentage text");
}
void verify_clipboard(HWND dlg){
    const auto url=GetDlgItem(dlg,ids::url);DWORD first=7,last=9;SendMessageW(url,EM_GETSEL,reinterpret_cast<WPARAM>(&first),reinterpret_cast<LPARAM>(&last));require(first==0&&last==0,"URL starts with empty selection");
    require(GetFocus()==GetDlgItem(dlg,ids::check),"initial focus is Check for updates");
    SendMessageW(url,EM_SETSEL,0,-1);SendMessageW(url,WM_COPY,0,0);require(OpenClipboard(dlg)!=FALSE,"native URL clipboard access");const auto handle=GetClipboardData(CF_UNICODETEXT);const auto copied=handle?static_cast<const wchar_t*>(GlobalLock(handle)):nullptr;const bool match=copied&&std::wstring(copied)==L"https://github.com/matedwq/Classic-Photo-Viewer-UI";if(copied)GlobalUnlock(handle);CloseClipboard();require(match,"selected read-only URL copies exact Unicode text");
    SendMessageW(url,WM_CHAR,L'X',1);require(text(dlg,ids::url)==L"https://github.com/matedwq/Classic-Photo-Viewer-UI","URL cannot be modified by typing");SendMessageW(url,EM_SETSEL,0,0);SetFocus(GetDlgItem(dlg,ids::check));
    click(dlg,ids::copy);require(OpenClipboard(dlg)!=FALSE,"Copy button clipboard access");const auto full_handle=GetClipboardData(CF_UNICODETEXT);const auto full_text=full_handle?static_cast<const wchar_t*>(GlobalLock(full_handle)):nullptr;const bool full_match=full_text&&std::wstring(full_text)==L"https://github.com/matedwq/Classic-Photo-Viewer-UI";if(full_text)GlobalUnlock(full_handle);CloseClipboard();require(full_match,"Copy button copies the complete URL without inserted wrapping newlines");SetFocus(GetDlgItem(dlg,ids::check));
}
struct FakeData {
    std::vector<std::uint8_t> payload;
    std::string metadata;
    std::atomic<unsigned> metadata_requests=0,asset_requests=0;
    unsigned metadata_failures{},metadata_delay{},chunk_delay=35;
};
class FakeResponse final:public Response {
    std::shared_ptr<FakeData> data_;bool metadata_;std::size_t at_{};ResponseHead head_;
public:
    FakeResponse(std::shared_ptr<FakeData> data,bool metadata):data_(std::move(data)),metadata_(metadata){head_.status=200;head_.content_length=metadata?data_->metadata.size():data_->payload.size();}
    const ResponseHead& head()const noexcept override{return head_;}
    std::size_t read(std::span<std::uint8_t> destination,std::stop_token stop)override{
        const auto delay=metadata_?0:data_->chunk_delay;for(unsigned n=0;n<delay;n+=5){if(stop.stop_requested())throw Cancelled{};Sleep(5);}
        if(stop.stop_requested())throw Cancelled{};
        const auto source=metadata_?std::span<const std::uint8_t>(reinterpret_cast<const std::uint8_t*>(data_->metadata.data()),data_->metadata.size()):std::span<const std::uint8_t>(data_->payload);
        const auto count=std::min({destination.size(),source.size()-at_,std::size_t(metadata_?16384:4096)});std::memcpy(destination.data(),source.data()+at_,count);at_+=count;return count;
    }
};
class FakeTransport final:public Transport {
    std::shared_ptr<FakeData> data_;
public:
    explicit FakeTransport(std::shared_ptr<FakeData> data):data_(std::move(data)){}
    std::unique_ptr<Response> get(const HttpsUrl&,RequestKind kind,std::stop_token stop)override{
        const bool metadata=kind==RequestKind::metadata;
        if(metadata){const unsigned count=++data_->metadata_requests;for(unsigned n=0;n<data_->metadata_delay;n+=5){if(stop.stop_requested())throw Cancelled{};Sleep(5);}if(count<=data_->metadata_failures)throw std::runtime_error("Fixture HTTPS certificate/connect failure.");}
        else ++data_->asset_requests;
        if(stop.stop_requested())throw Cancelled{};return std::make_unique<FakeResponse>(data_,metadata);
    }
};
std::shared_ptr<FakeData> fixture(const std::vector<std::uint8_t>& payload,std::string tag="9.8.7.6"){
    auto data=std::make_shared<FakeData>();data->payload=payload;data->metadata="{\"id\":1,\"draft\":false,\"prerelease\":false,\"tag_name\":\""+tag+"\",\"html_url\":\"https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/"+tag+"\",\"assets\":[{\"id\":2,\"name\":\"ClassicPhotoViewerSetup.exe\",\"state\":\"uploaded\",\"size\":"+std::to_string(payload.size())+",\"digest\":\"sha256:"+cpv::install::sha256(payload)+"\",\"browser_download_url\":\"https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/"+tag+"/ClassicPhotoViewerSetup.exe\"}]}";return data;
}
void deadline(ULONGLONG start){require(GetTickCount64()-start<20000,"native dialog probe deadline");}
void no_update(HWND owner,const fs::path& output,const std::vector<std::uint8_t>& payload){
    const std::wstring current(cpv::version_text);
    auto data=fixture(payload,std::string(current.begin(),current.end()));
    ids::Hooks hooks;hooks.transport=std::make_shared<FakeTransport>(data);
    const auto start=GetTickCount64();
    unsigned requests=0,ticks=0;RECT original{};
    hooks.pump=[&](HWND dlg,const State& state){
        deadline(start);
        auto check=GetDlgItem(dlg,ids::check),status=GetDlgItem(dlg,ids::status);
        if(state.phase()==Phase::idle){
            require(!has_visible_style(status)&&GetWindowRect(dlg,&original),"status starts hidden");
            ++requests;click(dlg,ids::check);return;
        }
        if(state.phase()==Phase::checking){
            require(!has_visible_style(status)&&text(dlg,ids::status).empty(),"recheck clears old result");return;
        }
        require(state.phase()==Phase::up_to_date,"current or older release produces inline status");
        require(IsWindowEnabled(dlg)&&IsWindowEnabled(check)&&GetLastActivePopup(dlg)==dlg,"check remains enabled");
        require(data->metadata_requests==requests&&data->asset_requests==0,"one metadata response per click and no automatic retries");
        require(text(dlg,ids::status)==L"No updates available."&&has_visible_style(status),"visible inline no-update result");
        require(!has_visible_style(GetDlgItem(dlg,ids::action))&&!has_visible_style(GetDlgItem(dlg,ids::indicator))&&!has_visible_style(GetDlgItem(dlg,ids::new_version)),"no new version or download controls");
        RECT button{},label{},window{};
        require(GetWindowRect(check,&button)&&GetWindowRect(status,&label)&&GetWindowRect(dlg,&window)&&EqualRect(&original,&window)&&label.left==button.left&&label.top>button.bottom,"inline result is directly below Check in unchanged dialog");
        if(++ticks==1&&requests==1)capture(dlg,output/L"up-to-date.bmp");
        if(ticks<12)return;
        if(requests==1){
            data->metadata=fixture(payload,"0.0.5")->metadata;
            ticks=0;++requests;click(dlg,ids::check);
            require(!has_visible_style(status)&&text(dlg,ids::status).empty(),"inline result cleared synchronously");
        }else click(dlg,IDCANCEL);
    };
    require(ids::show(owner,L"",std::move(hooks)),"two inline checks without notifications");
    drain();require(requests==2&&ticks==12&&owner_closes==0,"no stale completion or viewer shutdown");
}
void happy(HWND owner,const fs::path& output,const std::vector<std::uint8_t>& payload){
    auto data=fixture(payload);auto transport=std::make_shared<FakeTransport>(data);auto launches=std::make_shared<std::atomic<unsigned>>(0);auto starting_checked=std::make_shared<std::atomic_bool>(false);bool proceeded=false;unsigned stage=0,ready_ticks=0;RECT button{};std::vector<std::uint8_t> spinner;const auto begin=GetTickCount64();
    const std::wstring photo=L"C:\\Photos\\a picture \u0444\u043e\u0442\u043e.jpg";
    ids::Hooks hooks;hooks.transport=transport;hooks.launch=[launches,starting_checked,photo](const std::wstring& current){
        ++*launches;const auto deadline=GetTickCount64()+3000;
        while(!starting_checked->load(std::memory_order_acquire)&&GetTickCount64()<deadline)Sleep(5);
        return current==photo&&starting_checked->load(std::memory_order_acquire);
    };hooks.proceeded=[&]{proceeded=true;};
    hooks.pump=[&](HWND dlg,const State& state){
        if(stage==0&&state.phase()==Phase::idle)native_state(dlg,owner,output/L"native-state.txt");
        deadline(begin);verify_common(dlg,owner);
        if(stage==0&&state.phase()==Phase::idle){capture(dlg,output/L"idle.bmp");require(data->metadata_requests==0&&data->asset_requests==0,"opening the dialog makes zero requests");verify_clipboard(dlg);++stage;click(dlg,ids::check);}
        else if(stage==1&&state.phase()==Phase::available){require(data->metadata_requests==1&&data->asset_requests==0,"explicit check only downloads metadata");require(text(dlg,ids::action)==L"Download&&Install"&&IsWindowEnabled(GetDlgItem(dlg,ids::action)),"available action exact native caption");GetWindowRect(GetDlgItem(dlg,ids::action),&button);RECT version{},indicator{};GetWindowRect(GetDlgItem(dlg,ids::new_version),&version);GetWindowRect(GetDlgItem(dlg,ids::indicator),&indicator);require(version.right<indicator.left&&indicator.right<button.left,"indicator is between version and the unchanged action rectangle");capture(dlg,output/L"available.bmp");++stage;click(dlg,ids::action);}
        else if((stage==2||stage==3)&&state.phase()==Phase::downloading){require(!IsWindowEnabled(GetDlgItem(dlg,ids::action))&&IsWindowEnabled(GetDlgItem(dlg,ids::new_version)),"only the downloading action is gray; version stays enabled");require(*launches==0,"download never launches the installer");const auto shot=capture(dlg,output/(stage==2?L"downloading.bmp":L"downloading-next.bmp"));const auto pixels=region(shot,dlg,GetDlgItem(dlg,ids::indicator));if(stage==2)spinner=pixels;else require(spinner!=pixels,"small native spinner animates between frames");++stage;}
        else if(stage>=3&&state.phase()==Phase::ready){
            require(stage==4,"download exposes observable animated state");require(text(dlg,ids::action)==L"Reload"&&IsWindowEnabled(GetDlgItem(dlg,ids::action)),"verified download enables Reload");RECT current{};GetWindowRect(GetDlgItem(dlg,ids::action),&current);require(EqualRect(&button,&current)!=FALSE,"Reload uses the identical button rectangle");require(*launches==0&&!proceeded,"ready state never applies automatically");
            if(ready_ticks++==0){const auto shot=capture(dlg,output/L"ready.bmp");const auto pixels=region(shot,dlg,GetDlgItem(dlg,ids::indicator));unsigned green=0;for(std::size_t i=0;i<pixels.size();i+=3)if(pixels[i]==0&&pixels[i+1]==128&&pixels[i+2]==0)++green;require(green>5,"verified state has a static green circled check");}
            if(ready_ticks==3){++stage;click(dlg,ids::action);}
        }else if(stage==5&&state.phase()==Phase::starting){
            require(text(dlg,ids::action)==L"Reload"&&!IsWindowEnabled(GetDlgItem(dlg,ids::action)),"Reload stays gray with the same caption during installer readiness");
            require(IsWindowEnabled(GetDlgItem(dlg,ids::new_version))&&!proceeded&&owner_closes==0,"readiness wait keeps the version black and running viewer open");
            RECT current{};GetWindowRect(GetDlgItem(dlg,ids::action),&current);require(EqualRect(&button,&current)!=FALSE,"waiting Reload keeps the original button rectangle");
            capture(dlg,output/L"starting.bmp");starting_checked->store(true,std::memory_order_release);
        }
    };
    require(ids::show(owner,photo,std::move(hooks)),"happy native update dialog");drain();require(stage==5&&*launches==1&&starting_checked->load()&&proceeded&&owner_closes==1,"only explicit Reload confirms and closes the parent once");require(IsWindowEnabled(owner),"modal owner restored after dialog");
}
void download_rejected(HWND owner,const std::shared_ptr<FakeData>& data,const char* label){
    data->chunk_delay=0;unsigned stage=0;const auto start=GetTickCount64();ids::Hooks hooks;hooks.transport=std::make_shared<FakeTransport>(data);
    hooks.launch=[](const std::wstring&){throw std::runtime_error("invalid download must never launch");return false;};
    hooks.pump=[&](HWND dlg,const State& state){deadline(start);if(stage==0&&state.phase()==Phase::idle){++stage;click(dlg,ids::check);}else if(stage==1&&state.phase()==Phase::available){++stage;click(dlg,ids::action);}else if(stage==2&&state.phase()==Phase::error){require(state.retry()==Operation::download&&text(dlg,ids::action)==L"Download&&Install","invalid download stays retryable without Reload");require(has_visible_style(GetDlgItem(dlg,ids::status)),"download failure has a native error message");++stage;click(dlg,IDCANCEL);}};
    require(ids::show(owner,L"",std::move(hooks)),label);drain();require(stage==3&&owner_closes==1,"invalid download never closes viewer");
}
void failure_retry(HWND owner,const std::vector<std::uint8_t>& payload){
    auto data=fixture(payload);data->metadata_failures=1;unsigned stage=0,error_ticks=0;const auto start=GetTickCount64();ids::Hooks hooks;hooks.transport=std::make_shared<FakeTransport>(data);
    hooks.pump=[&](HWND dlg,const State& state){deadline(start);if(stage==0&&state.phase()==Phase::idle){++stage;click(dlg,ids::check);}else if(stage==1&&state.phase()==Phase::error){require(data->metadata_requests==1&&data->asset_requests==0,"failed HTTPS check does not retry automatically");require(IsWindowEnabled(GetDlgItem(dlg,ids::check))&&!has_visible_style(GetDlgItem(dlg,ids::action)),"failed check preserves explicit retry");if(++error_ticks==3){++stage;click(dlg,ids::check);}}else if(stage==2&&state.phase()==Phase::available){require(data->metadata_requests==2&&data->asset_requests==0,"explicit retry performs one new request");++stage;click(dlg,IDCANCEL);}};
    require(ids::show(owner,L"",std::move(hooks)),"HTTPS failure and explicit retry");drain();require(stage==3&&owner_closes==1,"failed check does not close viewer");
}
void cancellation(HWND owner,const std::vector<std::uint8_t>& payload,bool download){
    auto data=fixture(payload);data->metadata_delay=download?0:1000;data->chunk_delay=100;unsigned stage=0;ULONGLONG close_at=0;const auto start=GetTickCount64();ids::Hooks hooks;hooks.transport=std::make_shared<FakeTransport>(data);
    hooks.pump=[&](HWND dlg,const State& state){deadline(start);if(stage==0&&state.phase()==Phase::idle){++stage;click(dlg,ids::check);}else if(download&&stage==1&&state.phase()==Phase::available){++stage;click(dlg,ids::action);}else if((!download&&state.phase()==Phase::checking)||(download&&state.phase()==Phase::downloading&&data->asset_requests.load()!=0)){close_at=GetTickCount64();SendMessageW(dlg,WM_CLOSE,0,0);}};
    require(ids::show(owner,L"",std::move(hooks)),"close cancels native request");require(close_at&&GetTickCount64()-close_at<500,"closing never waits for the network worker");drain();require(owner_closes==1,"cancel does not close the viewer");
}
void reload_failure_retry(HWND owner,const std::vector<std::uint8_t>& payload){
    auto data=fixture(payload);data->chunk_delay=0;auto attempts=std::make_shared<std::atomic<unsigned>>(0);unsigned stage=0;const auto begin=GetTickCount64();ids::Hooks hooks;hooks.transport=std::make_shared<FakeTransport>(data);
    hooks.launch=[attempts](const std::wstring&){++*attempts;return false;};
    hooks.proceeded=[] {require(false,"rejected readiness must never approve parent shutdown");};
    hooks.pump=[&](HWND dlg,const State& state){
        deadline(begin);
        if(stage==0&&state.phase()==Phase::idle){++stage;click(dlg,ids::check);}
        else if(stage==1&&state.phase()==Phase::available){++stage;click(dlg,ids::action);}
        else if(stage==2&&state.phase()==Phase::ready){++stage;click(dlg,ids::action);}
        else if((stage==3||stage==4)&&state.phase()==Phase::error){
            require(text(dlg,ids::action)==L"Reload"&&IsWindowEnabled(GetDlgItem(dlg,ids::action)),"readiness failure preserves an explicit Reload retry");
            require(has_visible_style(GetDlgItem(dlg,ids::status))&&owner_closes==1,"readiness failure leaves the current viewer open with an error");
            require(*attempts==stage-2,"readiness is retried only after the next explicit click");
            if(stage++==3)click(dlg,ids::action);else click(dlg,IDCANCEL);
        }
    };
    require(ids::show(owner,L"",std::move(hooks)),"native Reload rejection and retry");drain();require(stage==5&&*attempts==2&&owner_closes==1,"two rejected Reload attempts never close the viewer");
}
void cancel_reload(HWND owner,const std::vector<std::uint8_t>& payload){
    auto data=fixture(payload);data->chunk_delay=0;auto release_wait=std::make_shared<std::atomic_bool>(false);auto proceeded=std::make_shared<std::atomic_bool>(false);unsigned stage=0;ULONGLONG close_at=0;const auto begin=GetTickCount64();ids::Hooks hooks;hooks.transport=std::make_shared<FakeTransport>(data);
    hooks.launch=[release_wait](const std::wstring&){const auto end=GetTickCount64()+3000;while(!release_wait->load(std::memory_order_acquire)&&GetTickCount64()<end)Sleep(5);return true;};
    hooks.proceeded=[proceeded]{proceeded->store(true);};
    hooks.pump=[&](HWND dlg,const State& state){
        deadline(begin);
        if(stage==0&&state.phase()==Phase::idle){++stage;click(dlg,ids::check);}
        else if(stage==1&&state.phase()==Phase::available){++stage;click(dlg,ids::action);}
        else if(stage==2&&state.phase()==Phase::ready){++stage;click(dlg,ids::action);}
        else if(stage==3&&state.phase()==Phase::starting){require(text(dlg,ids::action)==L"Reload"&&!IsWindowEnabled(GetDlgItem(dlg,ids::action)),"cancellable readiness keeps Reload disabled");close_at=GetTickCount64();++stage;SendMessageW(dlg,WM_CLOSE,0,0);release_wait->store(true,std::memory_order_release);}
    };
    require(ids::show(owner,L"",std::move(hooks)),"native Close cancels Reload readiness");require(close_at&&GetTickCount64()-close_at<500,"Close never waits for installer readiness");release_wait->store(true,std::memory_order_release);drain();require(stage==4&&!proceeded->load()&&owner_closes==1,"cancelled readiness cannot confirm or close the viewer later");
}
}
int run_probe(int argc,wchar_t** argv){try{
    if(argc!=3){std::cerr<<"Usage: update_dialog_probe OUTPUT_DIRECTORY SETUP_FIXTURE_EXE\n";return 2;}
    const fs::path output=fs::absolute(argv[1]),fixture_path=fs::absolute(argv[2]);fs::create_directories(output);const auto before=cpv::snapshot_file(fixture_path);const auto payload=load(fixture_path);const auto payload_sha=cpv::install::sha256(payload);const auto pe=cpv::install::inspect_pe(payload);
    require(pe.machine==0x8664&&pe.subsystem==2&&!pe.is_dll&&pe.file_version==cpv::install::Version{9,8,7,6}&&pe.original_filename==cpv::install::setup_filename,"test download is a genuine inert AMD64 Setup PE");
    const auto directories_before=staging_directories();WNDCLASSW cls{};cls.lpfnWndProc=owner_proc;cls.hInstance=GetModuleHandleW(nullptr);cls.hIcon=LoadIconW(cls.hInstance,MAKEINTRESOURCEW(101));require(cls.hIcon!=nullptr,"load the original product icon for native Update captures");cls.hCursor=LoadCursorW(nullptr,IDC_ARROW);cls.hbrBackground=GetSysColorBrush(COLOR_WINDOW);cls.lpszClassName=L"CPVUpdateQualificationOwner";require(RegisterClassW(&cls)!=0,"register native probe owner");
    const auto owner=CreateWindowW(cls.lpszClassName,L"Native Update qualification",WS_OVERLAPPEDWINDOW,80,80,800,600,nullptr,nullptr,cls.hInstance,nullptr);require(owner!=nullptr,"create native probe owner");ShowWindow(owner,SW_SHOW);UpdateWindow(owner);
    no_update(owner,output,payload);verify_staging(directories_before,output,"inline no-update result");
    happy(owner,output,payload);verify_staging(directories_before,output,"explicit test-only Reload");
    failure_retry(owner,payload);verify_staging(directories_before,output,"metadata retry");
    cancellation(owner,payload,false);verify_staging(directories_before,output,"metadata cancellation");
    cancellation(owner,payload,true);verify_staging(directories_before,output,"download cancellation");
    reload_failure_retry(owner,payload);verify_staging(directories_before,output,"readiness retry");
    cancel_reload(owner,payload);verify_staging(directories_before,output,"readiness cancellation");
    auto wrong_hash=fixture(payload);wrong_hash->payload.back()^=1;download_rejected(owner,wrong_hash,"digest mismatch rejected before Reload");verify_staging(directories_before,output,"digest rejection");
    auto wrong_version=fixture(payload,"9.8.7.7");download_rejected(owner,wrong_version,"PE release version mismatch rejected before Reload");verify_staging(directories_before,output,"version rejection");
    auto arm=payload;const auto pe_offset=static_cast<std::size_t>(arm[0x3c])|(static_cast<std::size_t>(arm[0x3d])<<8)|(static_cast<std::size_t>(arm[0x3e])<<16)|(static_cast<std::size_t>(arm[0x3f])<<24);require(pe_offset+6<arm.size(),"fixture PE machine offset");arm[pe_offset+4]=0x64;arm[pe_offset+5]=0xaa;download_rejected(owner,fixture(arm),"wrong architecture rejected before Reload");verify_staging(directories_before,output,"architecture rejection");
    std::vector<std::uint8_t> not_pe(512,0);not_pe[0]='M';not_pe[1]='Z';download_rejected(owner,fixture(not_pe),"malformed PE rejected before Reload");verify_staging(directories_before,output,"malformed PE rejection");
    for(unsigned iteration=0;iteration<12;++iteration){auto data=fixture(payload);ids::Hooks hooks;hooks.transport=std::make_shared<FakeTransport>(data);hooks.pump=[&](HWND dlg,const State& state){require(state.phase()==Phase::idle&&data->metadata_requests==0&&data->asset_requests==0,"reopen is idle with no stale completion or automatic network");click(dlg,IDCANCEL);};require(ids::show(owner,L"",std::move(hooks)),"repeated open/close");drain();}
    DestroyWindow(owner);UnregisterClassW(cls.lpszClassName,cls.hInstance);require(cpv::snapshot_file(fixture_path)==before&&cpv::install::sha256(load(fixture_path))==payload_sha,"all fake transport inputs remain byte-identical");require(staging_directories()==directories_before,"cancelled and test-only downloads leave no staging directory");
    std::ofstream report(output/L"report.json");report<<"{\"status\":\"PASS\",\"checks\":"<<checks<<",\"captured_states\":[\"idle\",\"up_to_date\",\"available\",\"downloading\",\"ready\",\"starting\"],\"native_width_dlu\":285,\"native_height_dlu\":205,\"fixture_sha256\":\""<<payload_sha<<"\",\"fixture_bytes\":"<<payload.size()<<",\"explicit_reload_launches\":1,\"owner_close_requests\":"<<owner_closes<<",\"readiness_caption_checked\":true,\"rejected_reload_attempts\":2,\"cancelled_reload_waits\":1,\"automatic_network_on_open\":0,\"real_network_requests\":0,\"repeated_open_close\":12,\"input_unchanged\":true,\"worker_drained\":true,\"staging_clean\":true}\n";require(static_cast<bool>(report),"write native UI qualification report");
    std::cout<<"update_dialog_probe: "<<checks<<" checks PASS\n";return 0;
}catch(const std::exception& error){
    std::cerr<<"update_dialog_probe: "<<error.what();if(!last_failure.empty())std::cerr<<" ("<<last_failure<<')';std::cerr<<'\n';
    if(argc>=2){std::ofstream diagnostic(fs::path(argv[1])/L"error.txt");diagnostic<<error.what()<<'\n'<<last_failure<<'\n';}
    return 1;
}}
int WINAPI wWinMain(HINSTANCE,HINSTANCE,PWSTR,int){
    int argc=0;auto** argv=CommandLineToArgvW(GetCommandLineW(),&argc);if(!argv)return 2;
    const int result=run_probe(argc,argv);LocalFree(argv);return result;
}
