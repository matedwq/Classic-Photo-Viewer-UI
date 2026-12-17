#include <windows.h>
#include <shellapi.h>
#include "install_engine.hpp"

int WINAPI wWinMain(HINSTANCE,HINSTANCE,PWSTR,int){
    using namespace cpv::install;
    constexpr auto title=L"Classic Photo Viewer";
    Request request;
    try{
        int argc=0;
        auto argv=CommandLineToArgvW(GetCommandLineW(),&argc);
        if(!argv)throw std::runtime_error("Cannot read uninstall arguments");
        std::vector<std::wstring> args(argv+1,argv+argc);
        LocalFree(argv);
        for(const auto& arg:args)if(arg==L"--quiet")request.quiet=true;
        if(args.empty())args.emplace_back(L"--uninstall");
        request=parse_arguments(args);
        const auto env=Environment::machine();
        if(request.action==Action::uninstall){
            if(!request.quiet&&MessageBoxW(nullptr,L"Remove Classic Photo Viewer for all users?\nYour photos and unrelated files will be kept.",
                title,MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2)!=IDYES)return 0;
            if(!handoff_uninstall(env,request))throw std::runtime_error("Run the uninstaller in the installation folder.");
            return 0;
        }
        if(request.action!=Action::uninstall_worker)throw std::runtime_error("Only removal is supported.");
        const auto result=execute_uninstall_worker(env,request);
        const bool clean=cleanup_uninstall_worker(request);
        if(!request.quiet){
            std::wstring message=L"Classic Photo Viewer has been uninstalled.";
            if(result.provider_pending)message+=L"\nWindows is still using the old thumbnail provider. Restart Windows to complete cleanup.";
            if(!result.preserved.empty())message+=L"\nChanged files or registration were preserved.";
            if(!clean)message+=L"\nWindows could not schedule removal of the temporary uninstaller in ProgramData.";
            MessageBoxW(nullptr,message.c_str(),title,MB_OK|MB_ICONINFORMATION);
        }
        return 0;
    }catch(const std::exception& error){
        cleanup_uninstall_worker(request);
        if(!request.quiet&&(request.action!=Action::uninstall_worker||dynamic_cast<const AfterShutdownError*>(&error))){
            std::string text=error.what();
            MessageBoxW(nullptr,std::wstring(text.begin(),text.end()).c_str(),title,MB_OK|MB_ICONERROR);
        }
        return 2;
    }
}
