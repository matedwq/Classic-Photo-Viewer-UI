#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif
#include <windows.h>
#include "file_checksums.hpp"
#include <stdexcept>
namespace cpv::detail {
struct ReadHandle {
    HANDLE value;
    explicit ReadHandle(const std::filesystem::path& path):value(CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ,
        nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL|FILE_FLAG_SEQUENTIAL_SCAN,nullptr)){}
    ~ReadHandle(){if(value!=INVALID_HANDLE_VALUE)CloseHandle(value);}
    ReadHandle(const ReadHandle&)=delete;
    ReadHandle& operator=(const ReadHandle&)=delete;
    bool valid() const noexcept{return value!=INVALID_HANDLE_VALUE;}
};
inline std::uint64_t pair(DWORD hi,DWORD lo){return (std::uint64_t(hi)<<32)|lo;}
inline FileSnapshot file_snapshot(HANDLE file){
    if(GetFileType(file)!=FILE_TYPE_DISK)throw std::runtime_error("not a disk file");
    BY_HANDLE_FILE_INFORMATION i{};
    FILE_BASIC_INFO basic{};
    if(!GetFileInformationByHandle(file,&i)||(i.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)||
       !GetFileInformationByHandleEx(file,FileBasicInfo,&basic,sizeof(basic)))
        throw std::runtime_error("file snapshot");
    return {pair(i.nFileSizeHigh,i.nFileSizeLow),pair(i.nFileIndexHigh,i.nFileIndexLow),
        pair(i.ftCreationTime.dwHighDateTime,i.ftCreationTime.dwLowDateTime),
        pair(i.ftLastWriteTime.dwHighDateTime,i.ftLastWriteTime.dwLowDateTime),
        static_cast<std::uint64_t>(basic.ChangeTime.QuadPart),i.dwVolumeSerialNumber};
}
inline bool path_matches(const std::filesystem::path& path,const FileSnapshot& expected){
    ReadHandle check(path);
    if(!check.valid())return false;
    return file_snapshot(check.value)==expected;
}
}
