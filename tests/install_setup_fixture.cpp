#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h>
#include <objbase.h>
#include "install_engine.hpp"
#include "install_embedded_payload.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <vector>
#ifndef CPV_INSTALL_TESTING
#error The isolated setup fixture must never be compiled as production.
#endif
int WINAPI wWinMain(HINSTANCE,HINSTANCE,PWSTR,int){
    CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    try{
        int argc=0;auto raw=CommandLineToArgvW(GetCommandLineW(),&argc);if(!raw)throw std::runtime_error("fixture argv");
        std::wstring id;std::vector<std::wstring> args;
        for(int i=1;i<argc;++i){if(std::wstring_view(raw[i])==L"--fixture-nonce"){if(!id.empty()||i+1==argc)throw std::runtime_error("fixture identity");id=raw[++i];}else args.emplace_back(raw[i]);}LocalFree(raw);
        const auto root=std::filesystem::temp_directory_path()/(L"CPV-Install-Test-"+id);
        auto environment=cpv::install::Environment::isolated(root,id);
        const auto payload=cpv::install::embedded::viewer();cpv::install::validate_payload(payload);
        if(args==std::vector<std::wstring>{L"--fixture-export"}){
            if(!std::filesystem::is_directory(root))throw std::runtime_error("missing fixture root");
            auto path=root/L"fixture-viewer.exe";if(std::filesystem::exists(path))throw std::runtime_error("fixture export collision");
            std::ofstream output(path,std::ios::binary);output.write(reinterpret_cast<const char*>(payload.bytes.data()),static_cast<std::streamsize>(payload.bytes.size()));output.close();if(!output)throw std::runtime_error("fixture export");CoUninitialize();return 0;
        }
        auto request=cpv::install::parse_arguments(args);request.quiet=true;
        if(cpv::install::handoff_uninstall(environment,request)){CoUninitialize();return 0;}
        const auto setup=cpv::install::read_regular_file(cpv::install::executable_path());
        cpv::install::execute(environment,{payload,setup,cpv::install::embedded::thumbnail()},request);
        cpv::install::cleanup_uninstall_worker(request);CoUninitialize();return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';CoUninitialize();return 2;}
}
