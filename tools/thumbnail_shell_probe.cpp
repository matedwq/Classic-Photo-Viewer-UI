#include "thumbnail_provider.hpp"
#include "thumbnail_probe_support.hpp"
#ifdef _WIN32
#include <shobjidl.h>
#include <shlwapi.h>
#include <tlhelp32.h>
#include <atomic>
#include <chrono>
#include <exception>
#include <iostream>
#include <mutex>
#include <thread>
using namespace thumbnail_probe;
namespace {
bool has_module(DWORD pid,const std::wstring& expected){
    HANDLE snapshot=CreateToolhelp32Snapshot(TH32CS_SNAPMODULE|TH32CS_SNAPMODULE32,pid);
    if(snapshot==INVALID_HANDLE_VALUE)return false;
    MODULEENTRY32W module{};module.dwSize=sizeof(module);bool found=false;
    if(Module32FirstW(snapshot,&module))do{
        if(_wcsicmp(module.szExePath,expected.c_str())==0){found=true;break;}
    }while(Module32NextW(snapshot,&module));
    CloseHandle(snapshot);return found;
}
void maximum(std::atomic<std::uint64_t>& target,std::uint64_t value){
    auto prior=target.load();while(prior<value&&!target.compare_exchange_weak(prior,value)){}
}
void observe_hosts(const std::wstring& dll,std::atomic<DWORD>& host,std::atomic<bool>& wrong_host,
    std::atomic<std::uint64_t>& peak_memory,std::atomic<std::uint64_t>& peak_commit){
    HANDLE snapshot=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0);
    if(snapshot==INVALID_HANDLE_VALUE)return;
    PROCESSENTRY32W process{};process.dwSize=sizeof(process);
    if(Process32FirstW(snapshot,&process))do{
        if(_wcsicmp(process.szExeFile,L"dllhost.exe")!=0&&
           _wcsicmp(process.szExeFile,L"explorer.exe")!=0&&process.th32ProcessID!=GetCurrentProcessId())continue;
        if(has_module(process.th32ProcessID,dll)){
            if(_wcsicmp(process.szExeFile,L"dllhost.exe")==0){
                host.store(process.th32ProcessID);
                HANDLE handle=OpenProcess(PROCESS_QUERY_INFORMATION|PROCESS_VM_READ,FALSE,process.th32ProcessID);
                if(handle){
                    PROCESS_MEMORY_COUNTERS_EX counters{};counters.cb=sizeof(counters);
                    if(GetProcessMemoryInfo(handle,reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&counters),sizeof(counters))){
                        maximum(peak_memory,counters.PeakWorkingSetSize);maximum(peak_commit,counters.PeakPagefileUsage);
                    }
                    CloseHandle(handle);
                }
            }
            else wrong_host.store(true);
        }
    }while(Process32NextW(snapshot,&process));
    CloseHandle(snapshot);
}
struct Row{Bitmap bitmap,cached;double cold_ms{},cached_ms{};unsigned cold_flags{},cached_flags{};bool cached_identical{};};
Row extract(const wchar_t* path,unsigned edge){
    Apartment apartment;ComPtr<IThumbnailCache> cache;ComPtr<IShellItem> item;
    hr(CoCreateInstance(CLSID_LocalThumbnailCache,nullptr,CLSCTX_INPROC_SERVER,__uuidof(IThumbnailCache),cache.address()),"system thumbnail cache");
    hr(SHCreateItemFromParsingName(path,nullptr,__uuidof(IShellItem),item.address()),"Shell item");
    Row row;
    auto invoke=[&](WTS_FLAGS flags,Bitmap& bitmap,unsigned& cache_flags){
        ComPtr<ISharedBitmap> shared;WTS_CACHEFLAGS returned{};WTS_THUMBNAILID id{};
        const auto start=std::chrono::steady_clock::now();
        const auto status=cache->GetThumbnail(item.get(),edge,flags,shared.put(),&returned,&id);
        if(FAILED(status)){
            const auto extension=std::filesystem::path(path).extension().wstring();
            wchar_t handler[128]{};
            DWORD length=128;
            const auto lookup=AssocQueryStringW(ASSOCF_NONE,ASSOCSTR_SHELLEXTENSION,
                extension.c_str(),cpv::thumbnail_handler_slot,handler,&length);
            const bool matched=lookup==S_OK&&_wcsicmp(handler,cpv::thumbnail_clsid_text)==0;
            const char* phase=(flags&WTS_INCACHEONLY)?"cache-only":"forced extraction";
            throw std::runtime_error(std::string("IThumbnailCache ")+phase+" HRESULT="+
                std::to_string(static_cast<unsigned long>(status))+" association_query="+
                std::to_string(static_cast<unsigned long>(lookup))+" expected_handler="+(matched?"yes":"no")+
                " after_ms="+std::to_string(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now()-start).count()));
        }
        const auto elapsed=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
        HBITMAP raw=nullptr;WTS_ALPHATYPE alpha=WTSAT_UNKNOWN;
        hr(shared->GetSharedBitmap(&raw),"shared cache bitmap");hr(shared->GetFormat(&alpha),"shared alpha format");
        bitmap=read_bitmap(raw,alpha,edge,false);cache_flags=static_cast<unsigned>(returned);
        return elapsed;
    };
    row.cold_ms=invoke(static_cast<WTS_FLAGS>(WTS_FORCEEXTRACTION|WTS_SLOWRECLAIM|WTS_SCALETOREQUESTEDSIZE),row.bitmap,row.cold_flags);
    row.cached_ms=invoke(static_cast<WTS_FLAGS>(WTS_INCACHEONLY|WTS_SCALETOREQUESTEDSIZE),row.cached,row.cached_flags);
    require((row.cached_flags&WTS_CACHED)!=0,"second request must use Windows cache");
    require(row.cached.width==row.bitmap.width&&row.cached.height==row.bitmap.height&&row.cached.alpha==row.bitmap.alpha,
        "cached bitmap geometry/alpha identity");
    // Windows owns cache encoding; Microsoft does not promise a lossless
    // round trip. Preserve both rasters and report exact equality separately.
    row.cached_identical=row.cached.bytes==row.bitmap.bytes;
    return row;
}
}
int wmain(int argc,wchar_t** argv){try{
    require(argc>=5&&argc<=12,"usage: thumbnail_shell_probe INSTALLED_DLL EDGE OUTPUT_DIRECTORY INPUT [INPUT...] (max 8)");
    const unsigned edge=edge_value(argv[2]);
    const auto dll=std::filesystem::canonical(argv[1]).wstring();
    const auto output=std::filesystem::path(argv[3]);std::filesystem::create_directories(output);
    require(!has_module(GetCurrentProcessId(),dll),"probe must not load provider in-process");
    std::atomic<DWORD> host{0};std::atomic<bool> wrong_host{false};
    std::atomic<std::uint64_t> host_peak_memory{0},host_peak_commit{0};
    std::jthread monitor([&](std::stop_token token){
        while(!token.stop_requested()){observe_hosts(dll,host,wrong_host,host_peak_memory,host_peak_commit);std::this_thread::sleep_for(std::chrono::milliseconds(20));}
        observe_hosts(dll,host,wrong_host,host_peak_memory,host_peak_commit);
    });
    const auto count=static_cast<unsigned>(argc-4);
    std::vector<Row> rows(count);std::vector<std::exception_ptr> errors(count);
    std::vector<std::jthread> workers;workers.reserve(count);
    for(unsigned i=0;i<count;++i)workers.emplace_back([&,i]{try{rows[i]=extract(argv[4+i],edge);}catch(...){errors[i]=std::current_exception();}});
    for(auto& worker:workers)worker.join();monitor.request_stop();monitor.join();
    bool failed=false;
    for(unsigned i=0;i<count;++i)if(errors[i]){
        failed=true;
        try{std::rethrow_exception(errors[i]);}
        catch(const std::exception& e){std::cerr<<"request "<<i<<" "<<e.what()<<"\n";}
    }
    if(failed){
        for(unsigned i=0;i<count;++i)if(!errors[i])std::cerr<<"request "<<i<<" extracted in "<<rows[i].cold_ms<<" ms, cached in "<<rows[i].cached_ms<<" ms\n";
        DWORD session=0;
        ProcessIdToSessionId(GetCurrentProcessId(),&session);
        std::cerr<<"session="<<session<<" isolated_host="<<host.load()<<" unexpected_host="<<wrong_host.load()<<"\n";
        return 1;
    }
    require(host.load()!=0,"native provider DLL was not observed in an isolated dllhost process");
    require(host_peak_memory.load()!=0,"isolated host memory measurement unavailable");
    require(!wrong_host.load()&&!has_module(GetCurrentProcessId(),dll),"provider appeared in Explorer/client process");
    std::cout<<"{\"status\":\"PASS\",\"mode\":\"system-thumbnail-cache\",\"isolated_host_pid\":"<<host.load()
        <<",\"concurrent_requests\":"<<count<<",\"rows\":[";
    for(unsigned i=0;i<count;++i){
        const auto& row=rows[i];save(output/(std::to_string(i)+".bgra"),row.bitmap.bytes);
        save(output/(std::to_string(i)+"-cached.bgra"),row.cached.bytes);
        if(i)std::cout<<',';
        std::cout<<"{\"index\":"<<i<<",\"width\":"<<row.bitmap.width<<",\"height\":"<<row.bitmap.height
            <<",\"alpha\":"<<unsigned(row.bitmap.alpha)<<",\"bytes\":"<<row.bitmap.bytes.size()<<",\"forced_extract_ms\":"<<row.cold_ms
            <<",\"cache_only_ms\":"<<row.cached_ms<<",\"cache_flags\":"<<row.cached_flags
            <<",\"cached_pixels_identical\":"<<(row.cached_identical?"true":"false")<<'}';
    }
    std::cout<<"],\"client_peak_working_set_bytes\":"<<peak_working_set()
        <<",\"observed_surrogate_peak_working_set_bytes\":"<<host_peak_memory.load()
        <<",\"observed_surrogate_peak_commit_bytes\":"<<host_peak_commit.load()<<"}\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
#endif
