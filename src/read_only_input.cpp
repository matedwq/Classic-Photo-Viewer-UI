#include "read_only_input.hpp"
#include "scientific.hpp"
#include "file_snapshot_win.hpp"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <thread>
#include <stdexcept>
namespace cpv {
namespace {
// Warm only the Windows file cache. Never decode speculative input, pin
// another raster or reuse file bytes after rename, write or replacement.
class AdjacentReader {
    std::mutex mutex_;
    std::condition_variable_any wake_;
    std::filesystem::path pending_;
    std::atomic<std::uint64_t> epoch_{};
    static constexpr DWORD chunk=256u<<10;
    std::vector<std::uint8_t> scratch;
    std::jthread worker_; // joined before scratch is destroyed
    void warm(std::stop_token stop,const std::filesystem::path& path,std::uint64_t ticket){
        const auto root=path.root_path();
        if(root.native().size()!=3||root.native()[1]!=L':'||GetDriveTypeW(root.c_str())!=DRIVE_FIXED)return;
        constexpr DWORD skip=FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_OFFLINE|
            0x00040000u|0x00400000u; // recall on open / data access
        for(auto dir=path.parent_path();dir!=root;dir=dir.parent_path()){
            if(dir.empty()||stop.stop_requested()||epoch_!=ticket||(GetFileAttributesW(dir.c_str())&skip))return;
        }
        if(GetFileAttributesW(path.c_str())&(skip|FILE_ATTRIBUTE_DIRECTORY))return;
        struct Handle {
            HANDLE h;
            ~Handle(){if(h!=INVALID_HANDLE_VALUE)CloseHandle(h);}
        } file{CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
                           nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr)};
        BY_HANDLE_FILE_INFORMATION info{};
        if(file.h==INVALID_HANDLE_VALUE||GetFileType(file.h)!=FILE_TYPE_DISK||
           !GetFileInformationByHandle(file.h,&info)||(info.dwFileAttributes&(skip|FILE_ATTRIBUTE_DIRECTORY)))return;
        auto left=std::min<std::uint64_t>(detail::pair(info.nFileSizeHigh,info.nFileSizeLow),16u<<20);
        scratch.resize(chunk);
        while(left&&!stop.stop_requested()&&epoch_==ticket){
            DWORD got=0;
            if(!ReadFile(file.h,scratch.data(),static_cast<DWORD>(std::min<std::uint64_t>(left,chunk)),&got,nullptr)||!got)return;
            left-=got;
        }
    }
    void run(std::stop_token stop){
        SetThreadPriority(GetCurrentThread(),THREAD_MODE_BACKGROUND_BEGIN);
        while(!stop.stop_requested()){
            std::unique_lock lock(mutex_);
            if(!wake_.wait(lock,stop,[&]{return !pending_.empty();}))return;
            auto path=std::move(pending_);
            pending_.clear();
            const auto ticket=epoch_.load();
            // Coalesce rapid keyboard repeats before opening a speculative
            // file. Never block the caller or wait on outstanding reads.
            if(wake_.wait_for(lock,stop,std::chrono::milliseconds(25),[&]{return epoch_!=ticket;}))continue;
            if(stop.stop_requested())return;
            lock.unlock();
            try{warm(stop,path,ticket);}catch(...){ /* optional read-ahead */ }
        }
    }
public:
    void request(const std::filesystem::path& path){
        std::lock_guard lock(mutex_);
        ++epoch_;
        pending_=path;
        if(path.empty()){wake_.notify_one();return;}
        if(!worker_.joinable())worker_=std::jthread([this](std::stop_token stop){run(stop);});
        wake_.notify_one();
    }
};
}
void prefetch_adjacent(const std::filesystem::path& path) noexcept{
    try{
        static AdjacentReader reader;
        reader.request(path);
    }catch(...){ /* navigation does not depend on prefetch */ }
}
std::vector<std::uint8_t> read_image_bytes(const std::filesystem::path& path,std::size_t limit,FileSnapshot* snapshot){
    detail::ReadHandle file(path);
    if(!file.valid())throw std::runtime_error("open read-only image");
    const auto before=detail::file_snapshot(file.value);
    if(!before.size||before.size>std::min(limit,science::xisf_limit))
        throw std::runtime_error("image input size");
    std::vector<std::uint8_t> result;
    if(before.size>image_input_limit){
        result.resize(8);
        DWORD got=0;
        if(!ReadFile(file.value,result.data(),8,&got,nullptr)||got!=8)
            throw std::runtime_error("image input size");
        if(!science::xisf_header(result)){
            std::uint8_t tail[40];
            LARGE_INTEGER pos{};pos.QuadPart=before.size-40;
            if(!SetFilePointerEx(file.value,pos,nullptr,FILE_BEGIN)||
               !ReadFile(file.value,tail,40,&got,nullptr)||got!=40||
               !science::nd_footer(tail,science::nd_legacy_head(result)))
                throw std::runtime_error("image input size");
            pos.QuadPart=8;
            if(!SetFilePointerEx(file.value,pos,nullptr,FILE_BEGIN))throw std::runtime_error("read image bytes");
        }
    }
    std::size_t offset=result.size();
    result.resize(static_cast<std::size_t>(before.size));
    while(offset<result.size()){
        const DWORD count=static_cast<DWORD>(std::min<std::size_t>(result.size()-offset,1024u*1024u));
        DWORD got=0;
        if(!ReadFile(file.value,result.data()+offset,count,&got,nullptr)||!got||got>count)
            throw std::runtime_error("read image bytes");
        offset+=got;
    }
    if(!science::within_viewer_limit(result))throw std::runtime_error("image input size");
    if(detail::file_snapshot(file.value)!=before||!detail::path_matches(path,before))
        throw std::runtime_error("image changed during read");
    if(snapshot)*snapshot=before;
    return result;
}
}
