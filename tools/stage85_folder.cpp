// Offline test of the desktop file selectors. No image data or decoding is timed.
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "windows_folder.hpp"
#else
#include "media.hpp"
#endif

namespace fs=std::filesystem;
static fs::path name(int i){
    static const char* formats[]={".PDF",".heic",".jxl",".djvu",".xps",".JPG",".eps",".dxf"};
    return std::to_string(10000+i)+formats[i%8];
}

int main(int argc,char**)try{
    if(argc>1){
        auto supported=[](std::wstring name){
            for(auto& ch:name)if(ch>=L'a'&&ch<=L'z')ch=static_cast<wchar_t>(ch-32);
#ifdef _WIN32
            return cpv::folder::supportedExtension(name);
#else
            return cpv::mac::supported(fs::path(std::string(name.begin(),name.end())));
#endif
        };
        for(const auto& entry:cpv::registered_formats)
            if(!supported(L"example"+std::wstring(entry.extension)))return 8;
        if(supported(L"example.ignore")||supported(L"example.gz")||
           !supported(L"file.nii.gz")||!supported(L"file.xcf.gz")||!supported(L"file.xcf.bz2"))return 9;
    }
    using Clock=std::chrono::steady_clock;
    auto dir=fs::temp_directory_path()/("cpv-folder-"+std::to_string(Clock::now().time_since_epoch().count()));
    if(!fs::create_directory(dir))return 2;
    struct Scope{
        fs::path dir;
        ~Scope(){std::error_code ec;fs::remove_all(dir,ec);}
    } scope{dir};
    constexpr int count=10000;
    auto create=[&](fs::path p){
        std::ofstream f(dir/p);
        if(!f)throw std::runtime_error("Failed to create empty entry");
    };
    for(int i=0;i<count;++i){
        int k=(i*7919)%count;
        create(name(k));
        auto prefix=std::to_string(10000+k);
        if(k%10==0)create(prefix+".ignore");
        if(k%100==0&&!fs::create_directory(dir/(prefix+".png")))return 3;
    }
#ifdef _WIN32
    cpv::folder::Index index;
#endif
    auto select=[&](int k,int delta,const fs::path& next,const fs::path& after){
        auto current=dir/name(k);
        auto start=Clock::now();
#ifdef _WIN32
        auto result=index.select(dir,current.filename(),delta);
        auto end=Clock::now();
        if(result.size()<2||result[0]!=next.native()||result[1]!=after.native())return false;
#else
        fs::path second;
        auto result=cpv::mac::adjacent(current,delta,&second);
        auto end=Clock::now();
        if(result!=dir/next||second!=dir/after)return false;
#endif
        std::cout<<std::chrono::duration<double,std::milli>(end-start).count()<<'\n';
        return true;
    };
    for(int i=0;i<=40+(argc>1?count:0);++i){
        int k=i==0?count-1:i==1?0:(i*317)%count;
        int delta=i%2?-1:1;
        if(!select(k,delta,name((count+k+delta)%count),name((count+k+2*delta)%count)))return 4;
    }
    create("09999.png");
    if(!select(0,-1,"09999.png",name(count-1)))return 5;
    fs::rename(dir/"09999.png",dir/"09999.ignore");
    if(!select(0,-1,name(count-1),name(count-2)))return 6;
    std::cout<<"PASS\n";
    return 0;
}catch(const std::exception& e){
    std::cerr<<e.what()<<'\n';
    return 7;
}
