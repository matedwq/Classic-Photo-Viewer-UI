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
#include <iostream>
#include <string>
#include <vector>
#ifdef _MSC_VER
#pragma comment(linker,"/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='amd64' publicKeyToken='6595b64144ccf1df' language='*'\"")
#endif

namespace {
constexpr wchar_t title[]=L"Classic Photo Viewer Setup";
bool select(cpv::install::Request& request,const cpv::install::Environment& env){
    const bool present=cpv::install::has_installation(env);
    const auto narrow_version=cpv::install::version_string(cpv::install::embedded::viewer_version);
    const std::wstring version(narrow_version.begin(),narrow_version.end());
    const std::wstring heading=L"Classic Photo Viewer "+version+L" (x64)";
    const std::wstring content=L"Install for the current user:\n"+env.directory().native()+L"\n\nThe portable viewer remains available separately.";
    TASKDIALOG_BUTTON fresh[]={{100,L"Install"}},existing[]={{100,L"Install / repair"},{101,L"Uninstall"}};
    TASKDIALOGCONFIG config{};config.cbSize=sizeof(config);config.dwFlags=TDF_ALLOW_DIALOG_CANCELLATION|TDF_SIZE_TO_CONTENT;
    config.dwCommonButtons=TDCBF_CANCEL_BUTTON;config.pszWindowTitle=title;config.pszMainInstruction=heading.c_str();config.pszContent=content.c_str();
    config.pszFooter=L"Choose default file associations through Windows Settings.";
    config.cButtons=present?2u:1u;config.pButtons=present?existing:fresh;config.nDefaultButton=100;
    if(!present){config.pszVerificationText=L"Register supported image formats in Open with";config.dwFlags|=TDF_VERIFICATION_FLAG_CHECKED;}
    int button=IDCANCEL;BOOL checked=TRUE;const auto status=TaskDialogIndirect(&config,&button,nullptr,&checked);
    if(FAILED(status))throw std::runtime_error("Cannot create the native setup dialog");
    if(button==IDCANCEL)return false;
    request.action=button==101?cpv::install::Action::uninstall:cpv::install::Action::install;request.associations=checked!=FALSE;return true;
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
        const auto own=cpv::install::read_regular_file(cpv::install::executable_path());const cpv::install::Package package{cpv::install::embedded::viewer(),own};
        cpv::install::validate_payload(package.viewer);
        if(request.action==cpv::install::Action::verify_package){
            cpv::install::execute(env,package,request);
            std::cout<<"{\"version\":\""<<cpv::install::version_string(package.viewer.version)<<"\",\"viewer_sha256\":\""<<package.viewer.expected_sha256<<"\",\"viewer_bytes\":"<<package.viewer.bytes.size()<<",\"setup_sha256\":\""<<cpv::install::sha256(own)<<"\",\"setup_bytes\":"<<own.size()<<"}\n";
            return 0;
        }
        if(interactive&&!select(request,env))return 0;
        if(request.action==cpv::install::Action::uninstall&&!request.quiet&&MessageBoxW(nullptr,L"Remove Classic Photo Viewer and its owned registration for this user?\nYour photos and unrelated files will be kept.",title,MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2)!=IDYES)return 0;
        if(cpv::install::handoff_uninstall(env,request))return 0;
        const auto result=cpv::install::execute(env,package,request);
        const bool worker_clean=cpv::install::cleanup_uninstall_worker(request);
        const bool update_clean=result.cleanup_deferred||cpv::install::cleanup_update_staging(request);
        if(!update_clean&&!request.quiet)MessageBoxW(nullptr,L"The update is installed. Windows retained the downloaded setup in its private update folder.",title,MB_OK|MB_ICONINFORMATION);
        if(!request.quiet&&request.action!=cpv::install::Action::apply_update&&request.action!=cpv::install::Action::default_apps){
            std::wstring message=result.installed?L"Classic Photo Viewer is installed.":L"Classic Photo Viewer has been uninstalled.";
            if(!result.preserved.empty())message+=L"\n\nFiles or registration changed outside the installer were preserved.";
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
