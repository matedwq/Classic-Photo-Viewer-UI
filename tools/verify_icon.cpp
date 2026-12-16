#include <windows.h>
#include <shellapi.h>
#include "../src/app_icon.hpp"
#include "../tests/window_icon_checks.hpp"
#include <set>
#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>
namespace {
namespace fs=std::filesystem;
using Bytes=std::vector<std::uint8_t>;
struct Module {
    HMODULE h{};
    explicit Module(const fs::path& p):h(LoadLibraryExW(p.c_str(),nullptr,LOAD_LIBRARY_AS_DATAFILE|LOAD_LIBRARY_AS_IMAGE_RESOURCE)){
        if(!h)throw std::runtime_error("cannot map resource module");
    }
    ~Module(){FreeLibrary(h);}
};
struct Name {
    WORD id{}; std::wstring text; bool numeric{};
    explicit Name(LPCWSTR p):numeric(IS_INTRESOURCE(p)!=0){
        if(numeric)id=static_cast<WORD>(reinterpret_cast<ULONG_PTR>(p));else text=p;
    }
    LPCWSTR ptr()const{return numeric?MAKEINTRESOURCEW(id):text.c_str();}
    std::string label()const{
        if(numeric)return "#"+std::to_string(id);
        int n=WideCharToMultiByte(CP_UTF8,0,text.data(),static_cast<int>(text.size()),nullptr,0,nullptr,nullptr);
        std::string out(static_cast<std::size_t>(n),'\0');
        if(n)WideCharToMultiByte(CP_UTF8,0,text.data(),static_cast<int>(text.size()),out.data(),n,nullptr,nullptr);
        return out;
    }
};
Bytes read(HMODULE h,LPCWSTR t,LPCWSTR n){
    auto r=FindResourceW(h,n,t);if(!r)throw std::runtime_error("resource missing");
    auto size=SizeofResource(h,r);if(!size||size>64u*1024u*1024u)throw std::runtime_error("resource size outside limit");
    auto p=static_cast<const std::uint8_t*>(LockResource(LoadResource(h,r)));
    if(!p)throw std::runtime_error("cannot map resource");
    return Bytes(p,p+size);
}
unsigned u16(const Bytes& b,std::size_t p){return unsigned(b.at(p))|(unsigned(b.at(p+1))<<8);}
std::uint32_t u32(const Bytes& b,std::size_t p){return u16(b,p)|(std::uint32_t(u16(b,p+2))<<16);}
void put32(Bytes& b,std::uint32_t v){for(unsigned i=0;i<4;i++)b.push_back(static_cast<std::uint8_t>(v>>(8*i)));}
bool png(const Bytes& b){
    constexpr std::uint8_t sig[]={137,80,78,71,13,10,26,10};
    return b.size()>=8&&std::equal(sig,sig+8,b.begin());
}
Bytes ico(HMODULE h,const Name& group,std::ostream& log){
    auto g=read(h,RT_GROUP_ICON,group.ptr());
    if(g.size()<6||u16(g,0)!=0||u16(g,2)!=1)throw std::runtime_error("invalid icon group");
    const auto n=u16(g,4);
    if(n==0||n>256||g.size()<6u+14u*n)throw std::runtime_error("invalid icon count");
    std::set<int> sizes(cpv::app_icon::sizes.begin(),cpv::app_icon::sizes.end());
    if(n!=50 || sizes.size()!=n)throw std::runtime_error("expected 50 distinct icon frames");
    Bytes result(g.begin(),g.begin()+6);
    std::vector<Bytes> payloads;
    std::uint32_t offset=6+16*n;
    for(unsigned i=0;i<n;i++){
        const auto p=6+14*i;
        auto id=u16(g,p+12);
        auto b=read(h,RT_ICON,MAKEINTRESOURCEW(id));
        if(b.size()!=u32(g,p+8)||b.size()>0xffffffffu-offset)throw std::runtime_error("invalid icon payload");
        const int side=g[p]?int(g[p]):256;
        if(g[p]!=g[p+1] || u16(g,p+6)!=32 || !png(b) || b.size()<33 ||
           b[24]!=8 || b[25]!=6 || sizes.erase(side)!=1)
            throw std::runtime_error("unexpected icon dimensions or format");
        auto handle=static_cast<HICON>(LoadImageW(h,group.ptr(),IMAGE_ICON,side,side,LR_DEFAULTCOLOR));
        const auto valid=cpv::icon_test::dimensions(handle,side);
        if(!handle || !DestroyIcon(handle) || !valid)
            throw std::runtime_error("Win32 did not load a 32-bit icon at the requested size");
        result.insert(result.end(),g.begin()+p,g.begin()+p+12);
        put32(result,offset);offset+=static_cast<std::uint32_t>(b.size());
        log<<"  frame "<<i<<": "<<(g[p]?unsigned(g[p]):256)<<"x"<<(g[p+1]?unsigned(g[p+1]):256)<<", bpp="<<u16(g,p+6)<<", bytes="<<b.size()<<", "<<(png(b)?"PNG":"DIB")<<"\n";
        payloads.push_back(std::move(b));
    }
    for(const auto& b:payloads)result.insert(result.end(),b.begin(),b.end());
    return result;
}
std::vector<Bytes> frames(const Bytes& b){
    if(b.size()<6||u16(b,0)!=0||u16(b,2)!=1)throw std::runtime_error("bad ICO");
    unsigned n=u16(b,4);
    if(!n||b.size()<6u+16u*n)throw std::runtime_error("bad directory");
    std::vector<Bytes> result;
    for(unsigned i=0;i<n;i++){
        auto p=6+16*i;std::size_t size=u32(b,p+8),off=u32(b,p+12);
        if(off>b.size()||size>b.size()-off)throw std::runtime_error("bad frame bounds");
        Bytes frame(b.begin()+p,b.begin()+p+12);
        frame.insert(frame.end(),b.begin()+off,b.begin()+off+size);
        result.push_back(std::move(frame));
    }
    std::sort(result.begin(),result.end());return result;
}
Bytes file(const fs::path& p){
    std::ifstream f(p,std::ios::binary);
    if(!f)throw std::runtime_error("cannot read file");
    return Bytes(std::istreambuf_iterator<char>(f),std::istreambuf_iterator<char>());
}
}
int wmain(int argc,wchar_t** argv){
    try{
        if(argc!=3)throw std::runtime_error("usage: cpv_verify_icon <application EXE> <build ICO>");
        Module m(argv[1]);auto actual=ico(m.h,Name(MAKEINTRESOURCEW(101)),std::cout);
        if(frames(actual)!=frames(file(argv[2])))throw std::runtime_error("embedded icon frames differ");
        HICON largeHandle{},smallHandle{};
        if(ExtractIconExW(argv[1],0,&largeHandle,&smallHandle,1)==0 || !largeHandle || !smallHandle)
            throw std::runtime_error("shell icon extraction failed");
        DestroyIcon(largeHandle);DestroyIcon(smallHandle);
        std::cout<<"Shell extraction and 50 Win32 sizes PASS\n";
        std::cout<<"Embedded icon metadata and frame payloads: byte-exact PASS\n";return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
