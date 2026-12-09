#include <windows.h>
#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <iterator>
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
struct Names{std::vector<Name> v;bool failed=false;};
BOOL CALLBACK addName(HMODULE,LPCWSTR,LPWSTR p,LONG_PTR ctx){
    auto& n=*reinterpret_cast<Names*>(ctx);
    try{n.v.emplace_back(p);return TRUE;}catch(...){n.failed=true;return FALSE;}
}
BOOL CALLBACK addType(HMODULE,LPWSTR p,LONG_PTR ctx){
    auto& n=*reinterpret_cast<Names*>(ctx);
    try{n.v.emplace_back(p);return TRUE;}catch(...){n.failed=true;return FALSE;}
}
std::vector<Name> names(HMODULE h,LPCWSTR t){
    Names n;SetLastError(ERROR_SUCCESS);
    if(!EnumResourceNamesW(h,t,addName,reinterpret_cast<LONG_PTR>(&n))){
        auto e=GetLastError();
        if(n.failed||(e!=ERROR_RESOURCE_TYPE_NOT_FOUND&&e!=ERROR_RESOURCE_NAME_NOT_FOUND))throw std::runtime_error("enumeration failed");
    }
    return std::move(n.v);
}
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
void save(const fs::path& p,const Bytes& b){
    std::ofstream f(p,std::ios::binary);
    f.write(reinterpret_cast<const char*>(b.data()),static_cast<std::streamsize>(b.size()));
    if(!f)throw std::runtime_error("write failed");
}
void array(std::ostream& f,const std::string& n,const Bytes& b){
    f<<"inline constexpr std::uint8_t "<<n<<"[] = {\n";
    for(std::size_t i=0;i<b.size();++i){
        if(i%24==0)f<<"    ";
        f<<"0x"<<std::hex<<std::setw(2)<<std::setfill('0')<<unsigned(b[i])<<",";
        if(i%24==23||i+1==b.size())f<<"\n";
    }
    f<<"};\n"<<std::dec;
}
bool png(const Bytes& b){
    constexpr std::uint8_t sig[]={137,80,78,71,13,10,26,10};
    return b.size()>=8&&std::equal(sig,sig+8,b.begin());
}
Bytes ico(HMODULE h,const Name& group,std::ostream& log){
    auto g=read(h,RT_GROUP_ICON,group.ptr());
    if(g.size()<6||u16(g,0)!=0||u16(g,2)!=1)throw std::runtime_error("invalid icon group");
    const auto n=u16(g,4);
    if(n==0||n>256||g.size()<6u+14u*n)throw std::runtime_error("invalid icon count");
    Bytes result(g.begin(),g.begin()+6);
    std::vector<Bytes> payloads;
    std::uint32_t offset=6+16*n;
    for(unsigned i=0;i<n;i++){
        const auto p=6+14*i;
        auto id=u16(g,p+12);
        auto b=read(h,RT_ICON,MAKEINTRESOURCEW(id));
        if(b.size()!=u32(g,p+8)||b.size()>0xffffffffu-offset)throw std::runtime_error("invalid icon payload");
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
        if(argc==4&&std::wstring(argv[1])==L"--verify"){
            Module m(argv[2]);auto actual=ico(m.h,Name(MAKEINTRESOURCEW(101)),std::cout);
            if(frames(actual)!=frames(file(argv[3])))throw std::runtime_error("embedded icon frames differ");
            std::cout<<"Embedded icon metadata and frame payloads: byte-exact PASS\n";return 0;
        }
        if(argc!=3)throw std::runtime_error("usage: cpv_asset_capture <source DLL> <output directory>");
        fs::path out=argv[2];fs::create_directories(out);Module m(argv[1]);
        std::ofstream log(out/L"inventory.txt"),header(out/L"original_graphics.hpp");
        if(!log||!header)throw std::runtime_error("cannot write inventory");
        header<<"#pragma once\n#include <cstdint>\nnamespace cpv::original_graphics {\n";
        auto groups=names(m.h,RT_GROUP_ICON);
        if(groups.empty())throw std::runtime_error("no icon groups found");
        log<<"Icon groups: "<<groups.size()<<"\n";
        for(std::size_t i=0;i<groups.size();++i){
            log<<"Group "<<i<<" "<<groups[i].label()<<"\n";
            auto b=ico(m.h,groups[i],log);
            save(out/(L"group_"+std::to_wstring(i)+L".ico"),b);
            array(header,"icon_group_"+std::to_string(i),b);
            if(i==0)save(out/L"candidate.ico",b);
        }
        log<<"Candidate: group 0 ("<<groups.front().label()<<"); visual selection pending.\n";
        Names types;
        if(!EnumResourceTypesW(m.h,addType,reinterpret_cast<LONG_PTR>(&types))||types.failed)throw std::runtime_error("type enumeration failed");
        std::size_t count=0;
        for(const auto& t:types.v)for(const auto& n:names(m.h,t.ptr())){
            auto b=read(m.h,t.ptr(),n.ptr());
            log<<"Resource "<<t.label()<<"/"<<n.label()<<" bytes="<<b.size();
            if(png(b)||(t.numeric&&t.id==2)){
                log<<" graphics_"<<count;
                array(header,"graphics_"+std::to_string(count),b);
                save(out/(L"graphics_"+std::to_wstring(count)+(png(b)?L".png":L".dib")),b);
                ++count;
            }
            log<<"\n";
        }
        header<<"}\n";log<<"Image resources captured: "<<count<<"\n";
        if(!header||!log)throw std::runtime_error("inventory write failed");
        std::cout<<"Icon groups: "<<groups.size()<<"; PNG/bitmap resources: "<<count<<"\n";
        return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
