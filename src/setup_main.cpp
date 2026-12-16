#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>
#include <objbase.h>
#include "install_engine.hpp"
#include "install_embedded_payload.hpp"
#include <stdexcept>
#include <cstring>
#include <iostream>
#include <string>
#include <vector>
#ifdef _MSC_VER
#pragma comment(linker,"/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='amd64' publicKeyToken='6595b64144ccf1df' language='*'\"")
#endif

namespace {
constexpr wchar_t title[]=L"Classic Photo Viewer Setup";
struct SetupDialog {
    cpv::install::Request* request{};
    std::optional<cpv::install::InstalledOptions> previous;
    bool thumbnail{},failed{};
    std::wstring heading,location;
    HFONT heading_font{};
    ~SetupDialog(){if(heading_font)DeleteObject(heading_font);}
};
INT_PTR CALLBACK setup_dialog(HWND window,UINT message,WPARAM wp,LPARAM lp){
    auto* state=reinterpret_cast<SetupDialog*>(GetWindowLongPtrW(window,DWLP_USER));
    if(message==WM_INITDIALOG){
        state=reinterpret_cast<SetupDialog*>(lp);SetWindowLongPtrW(window,DWLP_USER,reinterpret_cast<LONG_PTR>(state));
        const auto font=reinterpret_cast<HFONT>(SendMessageW(window,WM_GETFONT,0,0));
        auto control=[&](const wchar_t* kind,const wchar_t* text,DWORD style,int id,int x,int y,int width,int height){
            RECT r{x,y,x+width,y+height};MapDialogRect(window,&r);
            auto child=CreateWindowExW(0,kind,text,WS_CHILD|WS_VISIBLE|style,r.left,r.top,r.right-r.left,r.bottom-r.top,window,reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),GetModuleHandleW(nullptr),nullptr);
            if(!child){state->failed=true;return HWND{};}SendMessageW(child,WM_SETFONT,reinterpret_cast<WPARAM>(font),TRUE);return child;
        };
        auto heading=control(L"STATIC",state->heading.c_str(),SS_LEFT,200,14,12,312,18);
        LOGFONTW lf{};if(font&&GetObjectW(font,sizeof(lf),&lf)){lf.lfWeight=FW_BOLD;state->heading_font=CreateFontIndirectW(&lf);if(state->heading_font)SendMessageW(heading,WM_SETFONT,reinterpret_cast<WPARAM>(state->heading_font),TRUE);}
        control(L"STATIC",L"Install for the current user:",SS_LEFT,201,14,35,312,12);
        control(L"STATIC",state->location.c_str(),SS_LEFT|SS_NOPREFIX,202,14,50,312,28);
        control(L"BUTTON",L"Register supported image formats in Open with",BS_AUTOCHECKBOX|WS_TABSTOP,203,14,84,312,14);
        SendDlgItemMessageW(window,203,BM_SETCHECK,state->previous?state->previous->associations:TRUE,0);
        auto thumbnail=control(L"BUTTON",L"Windows thumbnails",BS_AUTOCHECKBOX|WS_TABSTOP,204,14,104,312,14);
        SendDlgItemMessageW(window,204,BM_SETCHECK,state->thumbnail&&(!state->previous||state->previous->thumbnails),0);EnableWindow(thumbnail,state->thumbnail);
        control(L"STATIC",L"Existing thumbnail providers are preserved. Choose default apps through Windows Settings.",SS_LEFT,205,14,128,312,26);
        control(L"BUTTON",state->previous?L"Apply / repair":L"Install",BS_DEFPUSHBUTTON|WS_TABSTOP,IDOK,116,166,66,16);
        auto remove=control(L"BUTTON",L"Uninstall",BS_PUSHBUTTON|WS_TABSTOP,101,188,166,66,16);EnableWindow(remove,state->previous.has_value());
        control(L"BUTTON",L"Cancel",BS_PUSHBUTTON|WS_TABSTOP,IDCANCEL,260,166,66,16);
        if(state->failed){EndDialog(window,-1);return TRUE;}
        return TRUE;
    }
    if(message==WM_COMMAND&&state){
        const auto id=LOWORD(wp);
        if(id==IDOK){state->request->action=cpv::install::Action::install;state->request->associations=SendDlgItemMessageW(window,203,BM_GETCHECK,0,0)==BST_CHECKED;state->request->associations_selected=true;state->request->thumbnails=state->thumbnail&&SendDlgItemMessageW(window,204,BM_GETCHECK,0,0)==BST_CHECKED;EndDialog(window,IDOK);return TRUE;}
        if(id==101&&state->previous){state->request->action=cpv::install::Action::uninstall;EndDialog(window,101);return TRUE;}
        if(id==IDCANCEL){EndDialog(window,IDCANCEL);return TRUE;}
    }
    if(message==WM_CLOSE){EndDialog(window,IDCANCEL);return TRUE;}
    return FALSE;
}
bool select(cpv::install::Request& request,const cpv::install::Environment& env,bool thumbnail){
    const auto narrow_version=cpv::install::version_string(cpv::install::embedded::viewer_version);
    const std::wstring version(narrow_version.begin(),narrow_version.end());
    SetupDialog state;state.request=&request;state.previous=cpv::install::installed_options(env);state.thumbnail=thumbnail;state.heading=L"Classic Photo Viewer "+version+L" (x64)";state.location=env.directory().native();
    DLGTEMPLATE dialog{};dialog.style=WS_POPUP|WS_CAPTION|WS_SYSMENU|DS_MODALFRAME|DS_SETFONT|DS_CENTER;dialog.cx=340;dialog.cy=194;
    std::vector<std::uint8_t> bytes(sizeof(dialog));std::memcpy(bytes.data(),&dialog,sizeof(dialog));
    auto word=[&](WORD value){bytes.push_back(static_cast<std::uint8_t>(value));bytes.push_back(static_cast<std::uint8_t>(value>>8));};
    auto text=[&](std::wstring_view value){for(auto c:value)word(static_cast<WORD>(c));word(0);};
    word(0);word(0);text(title);word(9);text(L"Segoe UI");
    const auto result=DialogBoxIndirectParamW(GetModuleHandleW(nullptr),reinterpret_cast<const DLGTEMPLATE*>(bytes.data()),nullptr,setup_dialog,reinterpret_cast<LPARAM>(&state));
    if(result==-1||state.failed)throw std::runtime_error("Cannot create the native setup dialog");return result==IDOK||result==101;
}
}
int WINAPI wWinMain(HINSTANCE,HINSTANCE,PWSTR,int){
    cpv::install::Request request;const auto com=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    struct ComCleanup{bool initialized;~ComCleanup(){if(initialized)CoUninitialize();}} cleanup{SUCCEEDED(com)};
    try{
        SetProcessDPIAware();INITCOMMONCONTROLSEX controls{sizeof(controls),ICC_STANDARD_CLASSES};if(!InitCommonControlsEx(&controls))throw std::runtime_error("Cannot initialize Windows controls");
        int count=0;auto argv=CommandLineToArgvW(GetCommandLineW(),&count);if(!argv)throw std::runtime_error("Cannot read setup command line");
        std::vector<std::wstring> args;for(int i=1;i<count;++i)args.emplace_back(argv[i]);LocalFree(argv);
        for(const auto& argument:args)if(argument==L"--quiet"||argument==L"--verify-package")request.quiet=true;
        request=cpv::install::parse_arguments(args);
        auto env=cpv::install::Environment::per_user();const bool interactive=request.action==cpv::install::Action::interactive;
        const auto own=cpv::install::read_regular_file(cpv::install::executable_path());const cpv::install::Package package{cpv::install::embedded::viewer(),own,cpv::install::embedded::thumbnail()};
        cpv::install::validate_payload(package.viewer);
        if(request.action==cpv::install::Action::verify_package){
            cpv::install::execute(env,package,request);
            std::cout<<"{\"version\":\""<<cpv::install::version_string(package.viewer.version)<<"\",\"viewer_sha256\":\""<<package.viewer.expected_sha256<<"\",\"viewer_bytes\":"<<package.viewer.bytes.size()<<",\"setup_sha256\":\""<<cpv::install::sha256(own)<<"\",\"setup_bytes\":"<<own.size();
            if(package.thumbnail)std::cout<<",\"thumbnail_sha256\":\""<<package.thumbnail->expected_sha256<<"\",\"thumbnail_bytes\":"<<package.thumbnail->bytes.size();
            std::cout<<"}\n";
            return 0;
        }
        if(interactive&&!select(request,env,package.thumbnail.has_value()))return 0;
        if(request.action==cpv::install::Action::uninstall&&!request.quiet&&MessageBoxW(nullptr,L"Remove Classic Photo Viewer and its owned registration for this user?\nYour photos and unrelated files will be kept.",title,MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2)!=IDYES)return 0;
        if(cpv::install::handoff_uninstall(env,request))return 0;
        const auto result=cpv::install::execute(env,package,request);
        const bool worker_clean=cpv::install::cleanup_uninstall_worker(request);
        const bool update_clean=result.cleanup_deferred||cpv::install::cleanup_update_staging(request);
        if(!update_clean&&!request.quiet)MessageBoxW(nullptr,L"The update is installed. Windows retained the downloaded setup in its private update folder.",title,MB_OK|MB_ICONINFORMATION);
        if(!request.quiet&&request.action!=cpv::install::Action::apply_update&&request.action!=cpv::install::Action::default_apps){
            std::wstring message=result.installed?L"Classic Photo Viewer is installed.":L"Classic Photo Viewer has been uninstalled.";
            if(!result.preserved.empty())message+=L"\n\nFiles or registration changed outside the installer were preserved.";
            if(!result.skipped_thumbnails.empty()){message+=L"\n\nExisting thumbnail providers were kept for:";for(const auto& extension:result.skipped_thumbnails)message+=L" "+extension;}
            if(!worker_clean)message+=L"\n\nWindows retained the temporary uninstaller in your Temp folder.";
            MessageBoxW(nullptr,message.c_str(),title,MB_OK|MB_ICONINFORMATION);
            if(interactive&&result.installed&&request.associations&&MessageBoxW(nullptr,L"Open Windows default-app settings?",title,MB_YESNO|MB_ICONQUESTION)==IDYES)cpv::install::open_default_apps();
        }
        return 0;
    }catch(const std::exception& e){
        cpv::install::cleanup_update_staging(request);
        std::cerr<<e.what()<<'\n';
        const bool bound=request.action==cpv::install::Action::apply_update||request.action==cpv::install::Action::uninstall_worker;
        if(!request.quiet&&(!bound||dynamic_cast<const cpv::install::AfterShutdownError*>(&e))){std::string text=e.what();std::wstring message(text.begin(),text.end());MessageBoxW(nullptr,message.c_str(),title,MB_OK|MB_ICONERROR);}
        return 2;
    }
}
