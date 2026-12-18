#include "thumbnail_provider.hpp"
#ifdef _WIN32
#include "thumbnail_admission.hpp"
#include "thumbnail_decode.hpp"
#include <objidl.h>
#include <propsys.h>
#include <thumbcache.h>
#include <atomic>
#include <chrono>
#include <cstring>
#include <limits>
#include <mutex>
#include <new>

namespace {
using namespace std::chrono_literals;
std::atomic<ULONG> objects{0},server_locks{0};
cpv::ThumbnailAdmission& admission(){static cpv::ThumbnailAdmission queue(2,8);return queue;}
// Marshalled IStream calls can dispatch a second request on the same STA.
// A synchronous nested callback cannot wait for the suspended caller's slot.
// Reuse only that thread's permit during stream I/O. The decoder itself never
// runs in parallel with its suspended caller. Limit recursion and extra input.
struct StreamFrame {
    static inline thread_local StreamFrame* current=nullptr;
    StreamFrame* outer;
    const void* provider;
    StreamFrame(const void* instance):outer(current),provider(instance){current=this;}
    ~StreamFrame(){current=outer;}
    static bool permits(const void* instance){
        unsigned depth=0;
        for(auto frame=current;frame;frame=frame->outer)
            if(frame->provider==instance||++depth>=4)return false;
        return true;
    }
};
struct ComError {HRESULT result;};
void checked(HRESULT result){if(FAILED(result))throw ComError{result};}
struct RequestCancellation {
    std::chrono::steady_clock::time_point deadline=std::chrono::steady_clock::now()+15s;
    bool timed_out=false;
    static bool requested(void* context) noexcept{
        auto& self=*static_cast<RequestCancellation*>(context);
        if(CoTestCancel()==RPC_E_CALL_CANCELED)return true;
        if(std::chrono::steady_clock::now()>=self.deadline){self.timed_out=true;return true;}
        return false;
    }
};
class ReadStream final:public cpv::ThumbnailInputStream {
    IStream& stream_;
public:
    explicit ReadStream(IStream& stream):stream_(stream){}
    bool length(std::uint64_t& bytes) override{
        STATSTG stat{};const HRESULT result=stream_.Stat(&stat,STATFLAG_NONAME);
        if(result==E_NOTIMPL||result==STG_E_INVALIDFUNCTION)return false;
        checked(result);bytes=stat.cbSize.QuadPart;return true;
    }
    bool seek(std::uint64_t offset) override{
        LARGE_INTEGER move{};ULARGE_INTEGER position{};
        move.QuadPart=static_cast<LONGLONG>(offset);
        auto result=stream_.Seek(move,STREAM_SEEK_SET,&position);
        if(result==E_NOTIMPL||result==STG_E_INVALIDFUNCTION)return false;
        checked(result);
        if(position.QuadPart!=offset)throw ComError{STG_E_SEEKERROR};
        return true;
    }
    void rewind() override{
        LARGE_INTEGER zero{};ULARGE_INTEGER position{};
        checked(stream_.Seek(zero,STREAM_SEEK_SET,&position));
        if(position.QuadPart)throw ComError{STG_E_SEEKERROR};
    }
    cpv::ThumbnailReadResult read(std::span<std::uint8_t> output) override{
        if(output.size()>std::numeric_limits<ULONG>::max())throw ComError{E_INVALIDARG};
        ULONG got=0;const auto result=stream_.Read(output.data(),static_cast<ULONG>(output.size()),&got);
        checked(result);
        if(result!=S_OK&&result!=S_FALSE)throw ComError{STG_E_READFAULT};
        // Some IStream implementations report S_OK on an empty EOF read.
        // An advertised nonempty remainder is still rejected by the core.
        return {got,result==S_FALSE||got==0};
    }
};
HRESULT failure(cpv::ThumbnailFailure reason) noexcept{
    switch(reason){
    case cpv::ThumbnailFailure::invalid:return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
    case cpv::ThumbnailFailure::unsupported:return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
    case cpv::ThumbnailFailure::budget:return HRESULT_FROM_WIN32(ERROR_FILE_TOO_LARGE);
    case cpv::ThumbnailFailure::cancelled:return HRESULT_FROM_WIN32(ERROR_CANCELLED);
    case cpv::ThumbnailFailure::stream:return STG_E_READFAULT;
    case cpv::ThumbnailFailure::busy:return HRESULT_FROM_WIN32(ERROR_BUSY);
    case cpv::ThumbnailFailure::timeout:return WTS_E_EXTRACTIONTIMEDOUT;
    }
    return E_FAIL;
}
class Provider final:public IInitializeWithStream,public IThumbnailProvider {
    std::atomic<ULONG> references_{1};
    std::timed_mutex mutex_;
    IStream* stream_=nullptr;
    ~Provider(){if(stream_)stream_->Release();objects.fetch_sub(1,std::memory_order_release);}
public:
    Provider(){objects.fetch_add(1,std::memory_order_relaxed);}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid,void** value) override{
        if(!value)return E_POINTER;
        *value=nullptr;
        if(iid==__uuidof(IUnknown)||iid==__uuidof(IInitializeWithStream))
            *value=static_cast<IInitializeWithStream*>(this);
        else if(iid==__uuidof(IThumbnailProvider))*value=static_cast<IThumbnailProvider*>(this);
        else return E_NOINTERFACE;
        AddRef();return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override{return references_.fetch_add(1,std::memory_order_relaxed)+1;}
    ULONG STDMETHODCALLTYPE Release() override{
        const ULONG count=references_.fetch_sub(1,std::memory_order_acq_rel)-1;
        if(!count)delete this;return count;
    }
    HRESULT STDMETHODCALLTYPE Initialize(IStream* stream,DWORD mode) override{
        if(!stream)return E_POINTER;
        try{
            std::lock_guard lock(mutex_);
            if(stream_)return HRESULT_FROM_WIN32(ERROR_ALREADY_INITIALIZED);
            if((mode&3)!=STGM_READ&&(mode&3)!=STGM_READWRITE)return STG_E_ACCESSDENIED;
            stream->AddRef();stream_=stream;return S_OK;
        }catch(const std::bad_alloc&){return E_OUTOFMEMORY;}
        catch(...){return E_FAIL;}
    }
    HRESULT STDMETHODCALLTYPE GetThumbnail(UINT edge,HBITMAP* output,WTS_ALPHATYPE* alpha) override{
        if(output)*output=nullptr;
        if(alpha)*alpha=WTSAT_UNKNOWN;
        if(!output||!alpha)return E_POINTER;
        if(!edge)return E_INVALIDARG;
        if(!StreamFrame::permits(this))return HRESULT_FROM_WIN32(ERROR_BUSY);
        AddRef();struct KeepAlive {Provider* self;~KeepAlive(){self->Release();}} keep{this};
        RequestCancellation request;
        try{
            std::unique_lock lock(mutex_,std::defer_lock);
            if(!lock.try_lock_for(5s))return WTS_E_EXTRACTIONTIMEDOUT;
            if(!stream_)return CO_E_NOTINITIALIZED;
            const cpv::ThumbnailCancellation cancel{RequestCancellation::requested,&request};
            // Queue admission precedes Stat/Read/input allocation. There is no
            // file-path fallback, source write, custom cache, or worker process.
            cpv::ThumbnailPermit permit;
            cpv::ThumbnailLimits limits;
            if(!StreamFrame::current)permit=admission().acquire(5s,cancel);
            else limits.input_bytes=4ULL*1024*1024;
            auto bytes=[&]{
                StreamFrame frame(this);
                ReadStream stream(*stream_);
                return cpv::read_thumbnail_input(stream,limits,cancel);
            }();
            auto result=cpv::decode_thumbnail(bytes,edge,limits,cancel,&admission());
            cancel.check();
            BITMAPINFO info{};
            info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
            info.bmiHeader.biWidth=static_cast<LONG>(result.bitmap.width);
            info.bmiHeader.biHeight=-static_cast<LONG>(result.bitmap.height);
            info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;info.bmiHeader.biCompression=BI_RGB;
            void* data=nullptr;HBITMAP bitmap=CreateDIBSection(nullptr,&info,DIB_RGB_COLORS,&data,nullptr,0);
            if(!bitmap||!data){if(bitmap)DeleteObject(bitmap);return E_OUTOFMEMORY;}
            struct BitmapOwner {HBITMAP value;~BitmapOwner(){if(value)DeleteObject(value);}} owner{bitmap};
            std::memcpy(data,result.bitmap.pixels.data(),result.bitmap.pixels.size());
            cancel.check();
            *alpha=result.bitmap.has_alpha?WTSAT_ARGB:WTSAT_RGB;
            *output=bitmap;owner.value=nullptr;return S_OK;
        }catch(const ComError& e){return e.result;}
        catch(const cpv::ThumbnailError& e){return request.timed_out?WTS_E_EXTRACTIONTIMEDOUT:failure(e.reason());}
        catch(const std::bad_alloc&){return E_OUTOFMEMORY;}
        catch(const std::exception&){return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);}
        catch(...){return E_FAIL;}
    }
};
class Factory final:public IClassFactory {
    std::atomic<ULONG> references_{1};
    ~Factory(){objects.fetch_sub(1,std::memory_order_release);}
public:
    Factory(){objects.fetch_add(1,std::memory_order_relaxed);}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid,void** value) override{
        if(!value)return E_POINTER;
        *value=nullptr;
        if(iid!=__uuidof(IUnknown)&&iid!=__uuidof(IClassFactory))return E_NOINTERFACE;
        *value=static_cast<IClassFactory*>(this);AddRef();return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override{return references_.fetch_add(1,std::memory_order_relaxed)+1;}
    ULONG STDMETHODCALLTYPE Release() override{
        const auto count=references_.fetch_sub(1,std::memory_order_acq_rel)-1;
        if(!count)delete this;return count;
    }
    HRESULT STDMETHODCALLTYPE CreateInstance(IUnknown* outer,REFIID iid,void** value) override{
        if(!value)return E_POINTER;
        *value=nullptr;
        if(outer)return CLASS_E_NOAGGREGATION;
        try{
            auto* provider=new Provider;
            const auto result=provider->QueryInterface(iid,value);provider->Release();return result;
        }catch(const std::bad_alloc&){return E_OUTOFMEMORY;}
        catch(...){return E_FAIL;}
    }
    HRESULT STDMETHODCALLTYPE LockServer(BOOL lock) override{
        auto count=server_locks.load(std::memory_order_relaxed);
        do{
            if(lock&&count==std::numeric_limits<ULONG>::max())return E_UNEXPECTED;
            if(!lock&&!count)return E_UNEXPECTED;
        }while(!server_locks.compare_exchange_weak(count,lock?count+1:count-1,std::memory_order_acq_rel));
        return S_OK;
    }
};
} // namespace
// Match the SDK declarations; exporting at link time avoids adding a different
// DLL storage attribute to the declarations already present in combaseapi.h.
#pragma comment(linker,"/EXPORT:DllGetClassObject")
#pragma comment(linker,"/EXPORT:DllCanUnloadNow")
STDAPI DllGetClassObject(REFCLSID clsid,REFIID iid,void** value){
    if(!value)return E_POINTER;
    *value=nullptr;
    if(clsid!=cpv::thumbnail_clsid)return CLASS_E_CLASSNOTAVAILABLE;
    try{
        auto* factory=new Factory;const auto result=factory->QueryInterface(iid,value);factory->Release();return result;
    }catch(const std::bad_alloc&){return E_OUTOFMEMORY;}
    catch(...){return E_FAIL;}
}
STDAPI DllCanUnloadNow(){
    return objects.load(std::memory_order_acquire)==0&&server_locks.load(std::memory_order_acquire)==0?S_OK:S_FALSE;
}
#endif
