#include "read_only_input.hpp"
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <algorithm>
#include <stdexcept>
namespace cpv {
namespace {
struct ReadHandle{
    HANDLE value;
    ~ReadHandle(){if(value!=INVALID_HANDLE_VALUE)CloseHandle(value);}
    ReadHandle(const ReadHandle&)=delete;
    ReadHandle& operator=(const ReadHandle&)=delete;
    explicit ReadHandle(HANDLE h):value(h){}
};
}
std::vector<std::uint8_t> read_image_bytes(const std::filesystem::path& path,std::size_t limit){
    // OPEN_EXISTING and GENERIC_READ are deliberate invariants. Do not
    // request write/delete access or create a file if opening fails.
    ReadHandle file(CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ,
        nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL|FILE_FLAG_SEQUENTIAL_SCAN,nullptr));
    if(file.value==INVALID_HANDLE_VALUE)throw std::runtime_error("open read-only image");
    if(GetFileType(file.value)!=FILE_TYPE_DISK)throw std::runtime_error("not a disk file");
    BY_HANDLE_FILE_INFORMATION info{};
    if(!GetFileInformationByHandle(file.value,&info)||(info.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY))
        throw std::runtime_error("not a regular image file");
    LARGE_INTEGER size{};
    if(!GetFileSizeEx(file.value,&size)||size.QuadPart<=0||
       static_cast<unsigned long long>(size.QuadPart)>std::min(limit,image_input_limit))
        throw std::runtime_error("image input size");
    std::vector<std::uint8_t> result(static_cast<std::size_t>(size.QuadPart));
    std::size_t offset=0;
    while(offset<result.size()){
        const DWORD count=static_cast<DWORD>(std::min<std::size_t>(result.size()-offset,1024u*1024u));
        DWORD got=0;
        if(!ReadFile(file.value,result.data()+offset,count,&got,nullptr)||!got||got>count)
            throw std::runtime_error("read image bytes");
        offset+=got;
    }
    LARGE_INTEGER after{};
    if(!GetFileSizeEx(file.value,&after)||after.QuadPart!=size.QuadPart)
        throw std::runtime_error("image changed during read");
    return result;
}
}
