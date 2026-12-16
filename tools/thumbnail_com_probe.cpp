#include "thumbnail_provider.hpp"
#include "thumbnail_probe_support.hpp"
#ifdef _WIN32
#include <propsys.h>
#include <shlwapi.h>
#include <chrono>
#include <iostream>
using namespace thumbnail_probe;
int wmain(int argc,wchar_t** argv){try{
    require(argc==5,"usage: thumbnail_com_probe DLL INPUT EDGE OUTPUT_BGRA");
    Apartment apartment;const unsigned edge=edge_value(argv[3]);
    HMODULE module=LoadLibraryExW(argv[1],nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
    require(module!=nullptr,"load native thumbnail DLL");
    struct ModuleOwner{HMODULE module;~ModuleOwner(){FreeLibrary(module);}} owner{module};
    using Entry=HRESULT(WINAPI*)(REFCLSID,REFIID,void**);
    using Unload=HRESULT(WINAPI*)();
    const auto entry=reinterpret_cast<Entry>(GetProcAddress(module,"DllGetClassObject"));
    const auto unload=reinterpret_cast<Unload>(GetProcAddress(module,"DllCanUnloadNow"));
    require(entry&&unload&&unload()==S_OK,"DLL exports and initial unload");
    Bitmap bitmap;double elapsed=0;
    {
        ComPtr<IClassFactory> factory;hr(entry(cpv::thumbnail_clsid,__uuidof(IClassFactory),factory.address()),"class factory");
        ComPtr<IInitializeWithStream> initialize;
        hr(factory->CreateInstance(nullptr,__uuidof(IInitializeWithStream),initialize.address()),"stream provider");
        ComPtr<IStream> stream;
        hr(SHCreateStreamOnFileEx(argv[2],STGM_READ|STGM_SHARE_DENY_NONE,0,FALSE,nullptr,stream.put()),"open source read-only");
        hr(initialize->Initialize(stream.get(),STGM_READ),"initialize provider");
        ComPtr<IThumbnailProvider> provider;
        hr(initialize->QueryInterface(__uuidof(IThumbnailProvider),provider.address()),"thumbnail interface");
        const auto start=std::chrono::steady_clock::now();
        HBITMAP raw=nullptr;WTS_ALPHATYPE alpha=WTSAT_UNKNOWN;
        hr(provider->GetThumbnail(edge,&raw,&alpha),"extract native thumbnail");
        struct BitmapOwner{HBITMAP value;~BitmapOwner(){DeleteObject(value);}} raw_owner{raw};
        elapsed=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
        bitmap=read_bitmap(raw,alpha,edge,true);
    }
    require(unload()==S_OK,"provider/stream/factory released before unload");
    save(argv[4],bitmap.bytes);
    std::cout<<"{\"status\":\"PASS\",\"mode\":\"direct-com\",\"width\":"<<bitmap.width
        <<",\"height\":"<<bitmap.height<<",\"alpha\":"<<unsigned(bitmap.alpha)<<",\"bytes\":"<<bitmap.bytes.size()
        <<",\"milliseconds\":"<<elapsed<<",\"peak_working_set_bytes\":"<<peak_working_set()<<"}\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
#endif
