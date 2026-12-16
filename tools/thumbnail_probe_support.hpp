#pragma once
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <thumbcache.h>
#include <psapi.h>
#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>
namespace thumbnail_probe {
template<class T> class ComPtr {
    T* pointer_=nullptr;
public:
    ComPtr()=default;
    ~ComPtr(){if(pointer_)pointer_->Release();}
    ComPtr(const ComPtr&)=delete;ComPtr& operator=(const ComPtr&)=delete;
    ComPtr(ComPtr&& other) noexcept:pointer_(other.pointer_){other.pointer_=nullptr;}
    T* get() const noexcept{return pointer_;}
    T* operator->() const noexcept{return pointer_;}
    void reset(){if(pointer_)pointer_->Release();pointer_=nullptr;}
    T** put(){if(pointer_)pointer_->Release();pointer_=nullptr;return &pointer_;}
    void** address(){return reinterpret_cast<void**>(put());}
};
inline void require(bool condition,const char* text){if(!condition)throw std::runtime_error(text);}
inline void hr(HRESULT value,const char* text){
    if(FAILED(value))throw std::runtime_error(std::string(text)+" HRESULT="+std::to_string(static_cast<unsigned long>(value)));
}
struct Apartment {
    Apartment(){hr(CoInitializeEx(nullptr,COINIT_MULTITHREADED),"COM initialize");}
    ~Apartment(){CoUninitialize();}
};
struct Bitmap {
    unsigned width{},height{};WTS_ALPHATYPE alpha=WTSAT_UNKNOWN;
    std::vector<std::uint8_t> bytes;
};
inline Bitmap read_bitmap(HBITMAP bitmap,WTS_ALPHATYPE alpha,unsigned edge,bool require_top_down){
    DIBSECTION section{};
    require(bitmap&&GetObjectW(bitmap,sizeof(section),&section)==sizeof(section),"32-bit DIB section required");
    require(section.dsBm.bmBits&&section.dsBm.bmBitsPixel==32&&section.dsBm.bmPlanes==1&&
        section.dsBm.bmWidth>0&&section.dsBm.bmHeight>0,"DIB pixel layout");
    require(!require_top_down||section.dsBmih.biHeight<0,"provider DIB must be top-down");
    const auto w=static_cast<unsigned>(section.dsBm.bmWidth),h=static_cast<unsigned>(section.dsBm.bmHeight);
    require(w<=edge&&h<=edge&&w<=1024&&h<=1024&&section.dsBm.bmWidthBytes==static_cast<LONG>(w*4),"DIB bounds/stride");
    require(alpha==WTSAT_RGB||alpha==WTSAT_ARGB,"DIB alpha declaration");
    Bitmap result{w,h,alpha,std::vector<std::uint8_t>(std::size_t(w)*h*4)};
    const auto* source=static_cast<const std::uint8_t*>(section.dsBm.bmBits);
    for(unsigned y=0;y<h;++y){
        const auto sy=section.dsBmih.biHeight<0?y:h-1-y;
        std::copy_n(source+std::size_t(sy)*w*4,std::size_t(w)*4,result.bytes.data()+std::size_t(y)*w*4);
    }
    for(std::size_t p=0;p<result.bytes.size();p+=4){
        if(alpha==WTSAT_RGB)result.bytes[p+3]=255;
        for(unsigned c=0;c<3;++c)require(result.bytes[p+c]<=result.bytes[p+3],"premultiplied alpha invariant");
    }
    return result;
}
inline void save(const std::filesystem::path& path,const std::vector<std::uint8_t>& bytes){
    std::ofstream file(path,std::ios::binary|std::ios::trunc);
    file.write(reinterpret_cast<const char*>(bytes.data()),static_cast<std::streamsize>(bytes.size()));
    require(static_cast<bool>(file),"bitmap output write");
}
inline std::uint64_t peak_working_set(){
    PROCESS_MEMORY_COUNTERS memory{};memory.cb=sizeof(memory);
    require(GetProcessMemoryInfo(GetCurrentProcess(),&memory,sizeof(memory))!=FALSE,"peak working set");
    return memory.PeakWorkingSetSize;
}
inline unsigned edge_value(const wchar_t* text){
    wchar_t* end=nullptr;const auto value=wcstoul(text,&end,10);
    require(end&&end!=text&&!*end&&value>=1&&value<=1024,"edge must be 1..1024");
    return static_cast<unsigned>(value);
}
} // namespace thumbnail_probe
#endif
