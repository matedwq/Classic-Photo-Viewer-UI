#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>
#include <objbase.h>
#include <shobjidl.h>
#include "install_engine.hpp"
#include "setup_dialog.hpp"
#include "install_embedded_payload.hpp"
#include <stdexcept>
#include <cstring>
#include <iostream>
#include <string>
#include <vector>
namespace {
using cpv::install::wizard::title;
using cpv::install::wizard::SetupDialog;
using cpv::install::wizard::setup_dialog;
void default_choices(const cpv::install::AssociationSet& selected){
    using namespace cpv::install::wizard;
    bool launched=true;
    review_defaults(selected,[](const std::wstring& ext){
        IApplicationAssociationRegistration* defaults=nullptr;
        if(FAILED(CoCreateInstance(CLSID_ApplicationAssociationRegistration,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&defaults)))||!defaults)
            return DefaultChoice::unknown;
        PWSTR current=nullptr;
        const auto hr=defaults->QueryCurrentDefault(ext.c_str(),AT_FILEEXTENSION,AL_EFFECTIVE,&current);
        defaults->Release();
        const auto choice=FAILED(hr)||!current?DefaultChoice::unknown:
            _wcsicmp(current,L"ClassicPhotoViewer.Image")==0?DefaultChoice::viewer:DefaultChoice::other;
        CoTaskMemFree(current);
        return choice;
    },[&]{
        try{cpv::install::open_default_apps();}
        catch(const std::exception&){launched=false;}
    },[&](const std::wstring& pending,const std::wstring& unknown){
        std::wstring message=launched?L"Choose Classic Photo Viewer in Windows Settings for the file types you want.":
            L"Open Windows Settings > Apps > Default apps to choose Classic Photo Viewer.";
        if(!pending.empty())message+=L"\n\nOther default apps:"+pending;
        if(!unknown.empty())message+=L"\n\nDefault not verified:"+unknown;
        message+=L"\n\nSelect Retry to check again or Cancel to finish setup.";
        return MessageBoxW(nullptr,message.c_str(),title,MB_RETRYCANCEL|MB_ICONINFORMATION)==IDRETRY;
    });
}
bool select(cpv::install::Request& request,const cpv::install::Environment& env,bool thumbnail,
            const std::optional<cpv::install::InstalledOptions>& prior){
    const auto narrow_version=cpv::install::version_string(cpv::install::embedded::viewer_version);
    const std::wstring version(narrow_version.begin(),narrow_version.end());
    SetupDialog state;state.request=&request;state.previous=cpv::install::installed_options(env);if(!state.previous&&prior){state.migrating=true;state.previous=prior;}state.thumbnail=thumbnail;state.heading=L"Classic Photo Viewer "+version+L" (x64)";state.location=env.directory().native();
    const auto bytes=cpv::install::wizard::window_template();
    const auto result=DialogBoxIndirectParamW(GetModuleHandleW(nullptr),reinterpret_cast<const DLGTEMPLATE*>(bytes.data()),nullptr,setup_dialog,reinterpret_cast<LPARAM>(&state));
    if(result==-1||state.failed)throw std::runtime_error("Cannot create the native setup dialog");return result==IDOK||result==cpv::install::wizard::remove_id;
}
}
int WINAPI wWinMain(HINSTANCE,HINSTANCE,PWSTR,int){
    cpv::ui::enable_dpi();
    cpv::install::Request request;const auto com=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    struct ComCleanup{bool initialized;~ComCleanup(){if(initialized)CoUninitialize();}} cleanup{SUCCEEDED(com)};
    try{
        cpv::install::wizard::initialize_controls();
        int count=0;auto argv=CommandLineToArgvW(GetCommandLineW(),&count);if(!argv)throw std::runtime_error("Cannot read setup command line");
        std::vector<std::wstring> args;for(int i=1;i<count;++i)args.emplace_back(argv[i]);LocalFree(argv);
        for(const auto& argument:args)if(argument==L"--quiet"||argument==L"--verify-package")request.quiet=true;
        request=cpv::install::parse_arguments(args);
        using namespace cpv::install;
        const bool interactive=request.action==Action::interactive;
        const auto own=cpv::install::read_regular_file(cpv::install::executable_path());const cpv::install::Package package{cpv::install::embedded::viewer(),own,cpv::install::embedded::thumbnail(),cpv::install::embedded::uninstaller()};
        cpv::install::validate_payload(package.viewer);
        if(request.action==cpv::install::Action::verify_package){
            cpv::install::execute(Environment::legacy_user(),package,request);
            std::cout<<"{\"version\":\""<<cpv::install::version_string(package.viewer.version)<<"\",\"viewer_sha256\":\""<<package.viewer.expected_sha256<<"\",\"viewer_bytes\":"<<package.viewer.bytes.size()<<",\"setup_sha256\":\""<<cpv::install::sha256(own)<<"\",\"setup_bytes\":"<<own.size();
            std::cout<<",\"uninstall_sha256\":\""<<package.uninstaller->expected_sha256<<"\",\"uninstall_bytes\":"<<package.uninstaller->bytes.size();
            if(package.thumbnail)std::cout<<",\"thumbnail_sha256\":\""<<package.thumbnail->expected_sha256<<"\",\"thumbnail_bytes\":"<<package.thumbnail->bytes.size();
            std::cout<<"}\n";
            return 0;
        }
        if(request.action==Action::default_apps){open_default_apps();return 0;}
        auto env=Environment::machine(request.directory);
        const auto legacy=Environment::legacy_user();
        const bool coordinator=request.action==Action::apply_update&&
            (targets_installation(env,request)||targets_installation(legacy,request));
        const bool manual=(interactive||request.action==Action::install)&&request.install_session.empty();
        const auto prior=manual&&!has_installation(env)?installed_options(legacy):std::nullopt;
        if(interactive){
            if(!select(request,env,package.thumbnail.has_value(),prior))return 0;
            env=Environment::machine(request.directory);
        }else if(prior){
            if(!request.associations_selected)request.selected_formats=prior->selected_formats;
            if(!request.thumbnails)request.thumbnails=false;
        }
        if(request.action==Action::uninstall&&!request.quiet&&MessageBoxW(nullptr,L"Remove Classic Photo Viewer for all users?\nYour photos and unrelated files will be kept.",title,MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2)!=IDYES)return 0;
        const bool admin_action=request.action==Action::install||request.action==Action::uninstall;
        const bool choose=request.choose_defaults;request.choose_defaults=false;
        Result result;
        if(coordinator)result=apply_installed_update(env,legacy,package,request);
        else if(admin_action&&!elevated()){
            if(!run_elevated(env,request))return 0;
            result.installed=request.action!=Action::uninstall;
        }else{
            if(handoff_uninstall(env,request))return 0;
            result=execute(env,package,request);
        }
        if(manual&&prior&&result.installed){
            try{retire_legacy_install(legacy,package);}catch(...){result.preserved.push_back(legacy.directory().native());}
        }
        const bool worker_clean=cpv::install::cleanup_uninstall_worker(request);
        const bool update_clean=result.cleanup_deferred||cpv::install::cleanup_update_staging(request);
        if(!update_clean&&!request.quiet)MessageBoxW(nullptr,L"The update is installed. Windows retained the downloaded setup in its private update folder.",title,MB_OK|MB_ICONINFORMATION);
        if(!request.quiet&&request.action!=cpv::install::Action::apply_update&&request.action!=cpv::install::Action::default_apps){
            std::wstring message=result.installed?L"Classic Photo Viewer is installed.":L"Classic Photo Viewer has been uninstalled.";
            if(result.provider_pending)message+=L"\nWindows is still using the old thumbnail provider. Restart Windows to complete cleanup.";
            if(!result.preserved.empty())message+=L"\n\nFiles or registration changed outside the installer were preserved.";
            if(!result.skipped_thumbnails.empty()){message+=L"\n\nExisting thumbnail providers were kept for:";for(const auto& extension:result.skipped_thumbnails)message+=L" "+extension;}
            if(!worker_clean)message+=L"\n\nWindows retained the temporary uninstaller in your Temp folder.";
            MessageBoxW(nullptr,message.c_str(),title,MB_OK|MB_ICONINFORMATION);
            if((interactive||choose)&&result.installed){
                const auto options=installed_options(env);
                if(options)default_choices(options->selected_formats);
            }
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
