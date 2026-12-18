#include "thumbnail_provider.hpp"
#include "thumbnail_test_fixtures.hpp"
#include "../tools/thumbnail_probe_support.hpp"
#ifdef _WIN32
#include <objidl.h>
#include <propsys.h>
#include <atomic>
#include <array>
#include <chrono>
#include <cstring>
#include <iostream>
#include <limits>
#include <thread>
#include <functional>
using namespace thumbnail_probe;
namespace {
std::atomic<unsigned> checks{0};
void check(bool value,const char* text){checks.fetch_add(1);require(value,text);}
struct Counts {
    std::atomic<unsigned> alive{0},reads{0},seeks{0},writes{0},active{0},peak{0};
};
class Stream final:public IStream {
    std::atomic<ULONG> references_{1};Counts& count_;thumbnail_fixture::Bytes bytes_;std::size_t position_=0;
    ~Stream(){count_.alive.fetch_sub(1);}
public:
    bool unknown_size=false,huge=false,zero_progress=false,fail_seek=false,fail_read=false,delay=false;
    std::function<void()> nested;
    ULONG chunk=std::numeric_limits<ULONG>::max();
    Stream(Counts& count,thumbnail_fixture::Bytes bytes):count_(count),bytes_(std::move(bytes)){count_.alive.fetch_add(1);}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid,void** out)override{
        if(!out)return E_POINTER;*out=nullptr;
        if(iid!=__uuidof(IUnknown)&&iid!=__uuidof(ISequentialStream)&&iid!=__uuidof(IStream))return E_NOINTERFACE;
        *out=static_cast<IStream*>(this);AddRef();return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef()override{return references_.fetch_add(1)+1;}
    ULONG STDMETHODCALLTYPE Release()override{const auto n=references_.fetch_sub(1)-1;if(!n)delete this;return n;}
    HRESULT STDMETHODCALLTYPE Read(void* out,ULONG bytes,ULONG* read)override{
        if(!read)return E_POINTER;*read=0;count_.reads.fetch_add(1);
        if(fail_read)return STG_E_ACCESSDENIED;
        if(nested&&position_==0){try{nested();}catch(...){return E_FAIL;}}
        if(zero_progress)return S_OK;
        if(delay&&position_==0){
            const auto now=count_.active.fetch_add(1)+1;auto peak=count_.peak.load();
            while(peak<now&&!count_.peak.compare_exchange_weak(peak,now)){}
            std::this_thread::sleep_for(std::chrono::milliseconds(120));count_.active.fetch_sub(1);
        }
        const auto n=std::min<std::size_t>({bytes,chunk,bytes_.size()-position_});
        if(n)std::memcpy(out,bytes_.data()+position_,n);position_+=n;*read=static_cast<ULONG>(n);
        return position_==bytes_.size()?S_FALSE:S_OK;
    }
    HRESULT STDMETHODCALLTYPE Write(const void*,ULONG,ULONG*)override{count_.writes.fetch_add(1);return STG_E_ACCESSDENIED;}
    HRESULT STDMETHODCALLTYPE Seek(LARGE_INTEGER move,DWORD origin,ULARGE_INTEGER* value)override{
        count_.seeks.fetch_add(1);if(fail_seek)return STG_E_SEEKERROR;
        if(origin!=STREAM_SEEK_SET||move.QuadPart<0||static_cast<ULONGLONG>(move.QuadPart)>bytes_.size())return STG_E_INVALIDFUNCTION;
        position_=static_cast<std::size_t>(move.QuadPart);if(value)value->QuadPart=position_;return S_OK;
    }
    HRESULT STDMETHODCALLTYPE SetSize(ULARGE_INTEGER)override{count_.writes.fetch_add(1);return STG_E_ACCESSDENIED;}
    HRESULT STDMETHODCALLTYPE CopyTo(IStream*,ULARGE_INTEGER,ULARGE_INTEGER*,ULARGE_INTEGER*)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE Commit(DWORD)override{count_.writes.fetch_add(1);return STG_E_ACCESSDENIED;}
    HRESULT STDMETHODCALLTYPE Revert()override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE LockRegion(ULARGE_INTEGER,ULARGE_INTEGER,DWORD)override{return STG_E_INVALIDFUNCTION;}
    HRESULT STDMETHODCALLTYPE UnlockRegion(ULARGE_INTEGER,ULARGE_INTEGER,DWORD)override{return STG_E_INVALIDFUNCTION;}
    HRESULT STDMETHODCALLTYPE Stat(STATSTG* stat,DWORD flags)override{
        if(!stat)return E_POINTER;
        if(unknown_size)return E_NOTIMPL;
        if(flags!=STATFLAG_NONAME)return E_INVALIDARG;
        *stat={};stat->type=STGTY_STREAM;stat->cbSize.QuadPart=huge?65ULL*1024*1024:bytes_.size();stat->grfMode=STGM_READ;return S_OK;
    }
    HRESULT STDMETHODCALLTYPE Clone(IStream**)override{return E_NOTIMPL;}
};
using Entry=HRESULT(WINAPI*)(REFCLSID,REFIID,void**);
using Unload=HRESULT(WINAPI*)();
Bitmap extract(IClassFactory* factory,Stream* stream,UINT edge,HRESULT expected=S_OK){
    ComPtr<IInitializeWithStream> initialize;hr(factory->CreateInstance(nullptr,__uuidof(IInitializeWithStream),initialize.address()),"create provider");
    hr(initialize->Initialize(stream,STGM_READ),"initialize stream");ComPtr<IThumbnailProvider> provider;
    hr(initialize->QueryInterface(__uuidof(IThumbnailProvider),provider.address()),"thumbnail interface");
    HBITMAP bitmap=reinterpret_cast<HBITMAP>(1);WTS_ALPHATYPE alpha=WTSAT_ARGB;
    const auto result=provider->GetThumbnail(edge,&bitmap,&alpha);
    check(result==expected,"expected GetThumbnail HRESULT");
    if(FAILED(result)){check(bitmap==nullptr&&alpha==WTSAT_UNKNOWN,"failure output initialization");return {};}
    struct Owner{HBITMAP value;~Owner(){DeleteObject(value);}} owner{bitmap};
    provider.reset();initialize.reset(); // caller's HBITMAP survives the COM object
    return read_bitmap(bitmap,alpha,std::min(edge,1024u),true);
}
void bitmap_readback_controls(){
    const thumbnail_fixture::Bytes expected{0,0,255,255,0,0,0,0,0,128,0,128,128,128,128,128,0,0,0,255,64,64,0,64};
    auto create=[&](bool top_down){
        BITMAPINFO info{};info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
        info.bmiHeader.biWidth=3;info.bmiHeader.biHeight=top_down?-2:2;
        info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;info.bmiHeader.biCompression=BI_RGB;
        void* bits=nullptr;const auto bitmap=CreateDIBSection(nullptr,&info,DIB_RGB_COLORS,&bits,nullptr,0);
        if(!bitmap||!bits){if(bitmap)DeleteObject(bitmap);throw std::runtime_error("create authored DIB control");}
        for(unsigned y=0;y<2;++y)
            std::memcpy(static_cast<std::uint8_t*>(bits)+y*12,expected.data()+(top_down?y:1-y)*12,12);
        return bitmap;
    };
    struct Owner{HBITMAP value;~Owner(){DeleteObject(value);}} top{create(true)},bottom{create(false)};
    const auto first=read_bitmap(top.value,WTSAT_ARGB,3,true);
    check(first.width==3&&first.height==2&&first.alpha==WTSAT_ARGB&&first.bytes==expected,
        "authored top-down DIB preserves orientation and alpha");
    const auto second=read_bitmap(bottom.value,WTSAT_ARGB,3,false);
    check(second.width==3&&second.height==2&&second.alpha==WTSAT_ARGB&&second.bytes==expected,
        "authored bottom-up DIB converts to the independent top-down pixels");
    bool rejected=false;
    try{(void)read_bitmap(bottom.value,WTSAT_ARGB,3,true);}
    catch(const std::runtime_error& e){rejected=std::strcmp(e.what(),"provider DIB memory must be top-down")==0;}
    check(rejected,"bottom-up provider-memory counterexample is rejected");
}
}
int wmain(int argc,wchar_t** argv){try{
    check(argc==2,"usage: thumbnail_com_tests DLL");Apartment apartment;
    HMODULE module=LoadLibraryExW(argv[1],nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
    check(module!=nullptr,"load DLL");struct ModuleOwner{HMODULE value;~ModuleOwner(){FreeLibrary(value);}} owner{module};
    const auto entry=reinterpret_cast<Entry>(GetProcAddress(module,"DllGetClassObject"));
    const auto unload=reinterpret_cast<Unload>(GetProcAddress(module,"DllCanUnloadNow"));
    check(entry&&unload&&unload()==S_OK,"exports and initial unload");
    check(!GetProcAddress(module,"DllRegisterServer")&&!GetProcAddress(module,"DllUnregisterServer"),"no self-registration exports");
    check(entry(cpv::thumbnail_clsid,__uuidof(IClassFactory),nullptr)==E_POINTER,"null factory output");
    void* invalid=reinterpret_cast<void*>(1);CLSID wrong{};
    check(entry(wrong,__uuidof(IClassFactory),&invalid)==CLASS_E_CLASSNOTAVAILABLE&&!invalid,"wrong CLSID");
    check(entry(cpv::thumbnail_clsid,__uuidof(IStream),&invalid)==E_NOINTERFACE&&!invalid,"unsupported factory IID");
    {
        IClassFactory* locked=nullptr;hr(entry(cpv::thumbnail_clsid,__uuidof(IClassFactory),reinterpret_cast<void**>(&locked)),"lock-only factory");
        hr(locked->LockServer(TRUE),"lock server without retained objects");locked->Release();
        check(unload()==S_FALSE,"server lock alone pins DLL");
        hr(entry(cpv::thumbnail_clsid,__uuidof(IClassFactory),reinterpret_cast<void**>(&locked)),"unlock factory");
        hr(locked->LockServer(FALSE),"unlock server");locked->Release();
        check(unload()==S_OK,"last server lock releases DLL");
        hr(entry(cpv::thumbnail_clsid,__uuidof(IClassFactory),reinterpret_cast<void**>(&locked)),"provider-only factory");
        IThumbnailProvider* only=nullptr;hr(locked->CreateInstance(nullptr,__uuidof(IThumbnailProvider),reinterpret_cast<void**>(&only)),"provider-only object");
        locked->Release();check(unload()==S_FALSE,"provider alone pins DLL");only->Release();
        check(unload()==S_OK,"last provider releases DLL");
    }
    Counts counts;const DWORD handles_before=GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS);
    bitmap_readback_controls();
    {
        ComPtr<IClassFactory> factory;hr(entry(cpv::thumbnail_clsid,__uuidof(IClassFactory),factory.address()),"factory");
        check(unload()==S_FALSE,"factory pins module");
        check(factory->LockServer(TRUE)==S_OK&&unload()==S_FALSE,"server lock");
        check(factory->LockServer(FALSE)==S_OK&&factory->LockServer(FALSE)==E_UNEXPECTED,"balanced server lock");
        check(factory->CreateInstance(factory.get(),__uuidof(IUnknown),&invalid)==CLASS_E_NOAGGREGATION&&!invalid,"aggregation rejected");
        {
            ComPtr<IInitializeWithStream> initialize;hr(factory->CreateInstance(nullptr,__uuidof(IInitializeWithStream),initialize.address()),"provider");
            ComPtr<IThumbnailProvider> thumbnail;hr(initialize->QueryInterface(__uuidof(IThumbnailProvider),thumbnail.address()),"thumbnail");
            ComPtr<IUnknown> one,two;hr(initialize->QueryInterface(__uuidof(IUnknown),one.address()),"identity 1");
            hr(thumbnail->QueryInterface(__uuidof(IUnknown),two.address()),"identity 2");check(one.get()==two.get(),"COM identity across interfaces");
            HBITMAP b=reinterpret_cast<HBITMAP>(1);WTS_ALPHATYPE a=WTSAT_ARGB;
            check(thumbnail->GetThumbnail(16,&b,&a)==CO_E_NOTINITIALIZED&&!b&&a==WTSAT_UNKNOWN,"uninitialized provider");
            check(thumbnail->GetThumbnail(16,nullptr,&a)==E_POINTER&&a==WTSAT_UNKNOWN,"null bitmap output");
            check(thumbnail->GetThumbnail(16,&b,nullptr)==E_POINTER&&!b,"null alpha output");
            check(initialize->Initialize(nullptr,STGM_READ)==E_POINTER,"null stream");
            auto* stream=new Stream(counts,thumbnail_fixture::bmp());
            check(initialize->Initialize(stream,STGM_WRITE)==STG_E_ACCESSDENIED,"write-only stream rejected");
            hr(initialize->Initialize(stream,STGM_READWRITE),"readwrite stream uses only reads");stream->Release();
            check(counts.alive.load()==1&&counts.reads.load()==0,"retained stream and lazy read");
            check(initialize->Initialize(stream,STGM_READ)==HRESULT_FROM_WIN32(ERROR_ALREADY_INITIALIZED),"single initialization");
        }
        check(counts.alive.load()==0,"stream released with provider");
        auto run=[&](auto configure,HRESULT expected,const auto& data){
            auto* stream=new Stream(counts,data);configure(*stream);
            try{auto result=extract(factory.get(),stream,3,expected);stream->Release();return result;}
            catch(...){stream->Release();throw;}
        };
        const auto bmp=thumbnail_fixture::bmp(),png=thumbnail_fixture::png();
        auto raster=run([](Stream&){},S_OK,png);
        const thumbnail_fixture::Bytes expected{0,0,255,255,0,0,0,0,0,128,0,128,128,128,128,128,0,0,0,255,64,64,0,64};
        check(raster.width==3&&raster.height==2&&raster.alpha==WTSAT_ARGB&&raster.bytes==expected,"exact premultiplied HBITMAP");
        raster=run([](Stream& s){s.unknown_size=true;},S_OK,bmp);
        check(raster.width==3&&raster.height==2&&raster.alpha==WTSAT_RGB,"unknown-size stream");
        raster=run([](Stream& s){s.chunk=3;},S_OK,bmp);
        check(raster.width==3&&raster.height==2,"successful short reads");
        const auto reads=counts.reads.load();
        run([](Stream& s){s.huge=true;},HRESULT_FROM_WIN32(ERROR_FILE_TOO_LARGE),bmp);
        check(counts.reads.load()==reads+1,"oversized non-CR2 rejected after signature");
        run([](Stream& s){s.zero_progress=true;},STG_E_READFAULT,bmp);
        run([](Stream& s){s.fail_read=true;},STG_E_ACCESSDENIED,bmp);
        run([](Stream& s){s.fail_seek=true;},STG_E_SEEKERROR,bmp);
        run([](Stream&){},HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED),thumbnail_fixture::Bytes{1,2,3,4});
        run([](Stream&){},HRESULT_FROM_WIN32(ERROR_INVALID_DATA),thumbnail_fixture::Bytes{'B','M'});
        // A hostile or marshalled stream may synchronously call the class
        // factory again on the reading thread. No nested call may starve its
        // own parent or escape the input/depth limits.
        std::function<void(unsigned)> reenter;
        reenter=[&](unsigned depth){
            auto nested=run([&](Stream& stream){
                stream.nested=[&,depth]{reenter(depth+1);};
            },depth==4?HRESULT_FROM_WIN32(ERROR_BUSY):S_OK,bmp);
            if(depth<4)check(nested.width==3&&nested.height==2,"nested stream extraction");
        };
        reenter(0);
        check(counts.alive.load()==0,"nested streams released");
        // Six independent callers must queue, not fail busy. Delayed first
        // reads expose the production admission limit without slowing codecs.
        std::atomic<bool> start{false};std::array<std::exception_ptr,6> failures{};std::vector<std::jthread> threads;
        for(unsigned i=0;i<6;++i)threads.emplace_back([&,i](std::stop_token token){
            try{
                while(!start.load()){if(token.stop_requested())return;std::this_thread::sleep_for(std::chrono::milliseconds(1));}
                Apartment thread_apartment;auto* stream=new Stream(counts,bmp);stream->delay=true;
                try{const auto row=extract(factory.get(),stream,3);check(row.width==3,"concurrent thumbnail");stream->Release();}
                catch(...){stream->Release();throw;}
            }catch(...){failures[i]=std::current_exception();}
        });
        start.store(true);
        for(auto& thread:threads)thread.join();for(const auto& error:failures)if(error)std::rethrow_exception(error);
        check(counts.peak.load()==2,"two active native requests, bounded queue succeeds");
        check(counts.alive.load()==0&&counts.writes.load()==0,"all streams released and never written");
    }
    check(unload()==S_OK,"all COM objects and locks released");
    const DWORD handles_after=GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS);
    check(handles_after==handles_before,"no HBITMAP/GDI handle leaks");
    std::cout<<"{\"status\":\"PASS\",\"checks\":"<<checks.load()<<",\"concurrent_requests\":6,\"peak_active\":"<<counts.peak.load()
        <<",\"source_writes\":"<<counts.writes.load()<<",\"live_streams\":"<<counts.alive.load()<<"}\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
#endif
