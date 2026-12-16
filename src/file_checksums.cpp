#include "file_snapshot_win.hpp"
#include <algorithm>
#include <vector>
namespace cpv {
FileSnapshot snapshot_file(const std::filesystem::path& path){
    detail::ReadHandle file(path);
    if(!file.valid())throw std::runtime_error("open read-only file");
    return detail::file_snapshot(file.value);
}
FileChecksumResult checksum_file(const std::filesystem::path& path,
    const FileSnapshot& expected,std::stop_token stop,const ChecksumProgress& progress){
    using S=ChecksumStatus;
    auto result=[](S status){return FileChecksumResult{status,std::nullopt};};
    try{
        if(stop.stop_requested())return result(S::cancelled);
        detail::ReadHandle file(path);
        if(!file.valid()){
            auto error=GetLastError();
            return result(error==ERROR_FILE_NOT_FOUND||error==ERROR_PATH_NOT_FOUND?S::source_changed:S::io_error);
        }
        if(detail::file_snapshot(file.value)!=expected)return result(S::source_changed);
        auto cancelled=[&](std::uint64_t n){
            if(stop.stop_requested())return true;
            return (progress&&!progress(n,expected.size))||stop.stop_requested();
        };
        if(cancelled(0))return result(S::cancelled);
        ChecksumStream stream;
        std::vector<std::uint8_t> buffer(checksum_read_chunk);
        while(stream.size()<expected.size){
            if(stop.stop_requested())return result(S::cancelled);
            DWORD want=static_cast<DWORD>(std::min<std::uint64_t>(buffer.size(),expected.size-stream.size()));
            DWORD got=0;
            if(!ReadFile(file.value,buffer.data(),want,&got,nullptr))return result(S::io_error);
            if(!got||got>want)return result(S::source_changed);
            stream.update(std::span<const std::uint8_t>(buffer.data(),got));
            if(cancelled(stream.size()))return result(S::cancelled);
        }
        // Verify EOF, identity, size, write/change times, and the current path
        // while the deny-write/delete handle is still held.
        DWORD extra=0;
        if(!ReadFile(file.value,buffer.data(),1,&extra,nullptr))return result(S::io_error);
        if(extra||detail::file_snapshot(file.value)!=expected||!detail::path_matches(path,expected))
            return result(S::source_changed);
        auto values=stream.digest();
        if(stop.stop_requested())return result(S::cancelled);
        return {S::success,std::move(values)};
    }catch(const std::exception&){return result(S::io_error);}
}
}
