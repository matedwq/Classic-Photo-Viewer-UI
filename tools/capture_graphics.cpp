#include <windows.h>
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
std::uint32_t be32(const Bytes& b,std::size_t p){
    return (std::uint32_t(b.at(p))<<24)|(std::uint32_t(b.at(p+1))<<16)|(std::uint32_t(b.at(p+2))<<8)|b.at(p+3);
}
std::string htmlEscape(const std::string& s){
    std::string out;
    for(char c:s){switch(c){case '&':out+="&amp;";break;case '<':out+="&lt;";break;case '>':out+="&gt;";break;case '"':out+="&quot;";break;default:out+=c;}}
    return out;
}
std::string base64(const Bytes& b){
    constexpr char alphabet[]="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;out.reserve((b.size()+2)/3*4);
    for(std::size_t i=0;i<b.size();i+=3){
        unsigned n=(unsigned(b[i])<<16)|((i+1<b.size()?unsigned(b[i+1]):0u)<<8)|(i+2<b.size()?unsigned(b[i+2]):0u);
        out+=alphabet[(n>>18)&63];out+=alphabet[(n>>12)&63];
        out+=i+1<b.size()?alphabet[(n>>6)&63]:'=';
        out+=i+2<b.size()?alphabet[n&63]:'=';
    }
    return out;
}
struct PngInfo{std::uint32_t width{},height{};unsigned depth{},color{},interlace{};std::size_t idat{};};
PngInfo inspectPng(const Bytes& b){
    if(!png(b)||b.size()<33||be32(b,8)!=13||std::string(b.begin()+12,b.begin()+16)!="IHDR")throw std::runtime_error("invalid PNG header");
    PngInfo p{be32(b,16),be32(b,20),b[24],b[25],b[28],0};
    if(!p.width||!p.height||p.width>32768||p.height>32768)throw std::runtime_error("PNG dimensions outside inventory limit");
    bool end=false;
    for(std::size_t i=8;i<b.size();){
        if(b.size()-i<12)throw std::runtime_error("truncated PNG chunk");
        const auto n=be32(b,i);
        if(n>b.size()-i-12)throw std::runtime_error("PNG chunk outside resource");
        std::string t(b.begin()+i+4,b.begin()+i+8);
        if(t=="IDAT")p.idat+=n;
        i+=12+n;
        if(t=="IEND"){if(n!=0)throw std::runtime_error("invalid IEND");end=true;break;}
    }
    if(!end||!p.idat)throw std::runtime_error("missing PNG image data");
    return p;
}
void htmlImage(std::ostream& f,const std::string& name,const Bytes& b){
    auto p=inspectPng(b);
    f<<"<article><strong>"<<htmlEscape(name)<<"</strong><p>"<<p.width<<" x "<<p.height<<" | "<<p.depth<<" bit | color "<<p.color<<" | "<<b.size()<<" bytes</p><div class='preview'><img alt='Original resource' src='data:image/png;base64,"<<base64(b)<<"'></div></article>\n";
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
        std::ofstream log(out/L"inventory.txt"),header(out/L"original_graphics.hpp"),atlas(out/L"atlas.html"),catalog(out/L"catalog.tsv");
        if(!log||!header||!atlas||!catalog)throw std::runtime_error("cannot write inventory");
        atlas<<"<!doctype html><html lang='en'><meta charset='utf-8'><title>Windows 10 Photo Viewer resource atlas</title><style>body{font:14px Segoe UI,sans-serif;background:#fff;color:#222;margin:24px}section{display:grid;grid-template-columns:repeat(auto-fit,minmax(240px,1fr));gap:12px}article{border:1px solid #bbb;padding:12px;overflow:auto}p{font-size:12px}img{display:block;max-width:none} .preview{padding:8px;background:repeating-conic-gradient(#eee 0% 25%,#bbb 0% 50%) 0/16px 16px;overflow:auto}</style><h1>Original Windows 10 graphics</h1><p>Original PNG payloads; no resampling or re-encoding. Diagnostic browser preview only. Numeric resource IDs are not semantic button mappings.</p><h2>Icon groups (PNG frames)</h2><section>\n";
        catalog<<"index\ttype\tname\tbytes\twidth\theight\tbit_depth\tcolor_type\tinterlace\tidat_bytes\tduplicate_of\n";
        header<<"#pragma once\n#include <cstdint>\nnamespace cpv::original_graphics {\n";
        auto groups=names(m.h,RT_GROUP_ICON);
        if(groups.empty())throw std::runtime_error("no icon groups found");
        log<<"Icon groups: "<<groups.size()<<"\n";
        std::vector<Bytes> icons;
        for(std::size_t i=0;i<groups.size();++i){
            log<<"Group "<<i<<" "<<groups[i].label()<<"\n";
            auto b=ico(m.h,groups[i],log);
            save(out/(L"group_"+std::to_wstring(i)+L".ico"),b);
            array(header,"icon_group_"+std::to_string(i),b);
            if(i==0)save(out/L"candidate.ico",b);
            auto n=u16(b,4);
            for(unsigned j=0;j<n;++j){
                auto pos=6+16*j;auto size=u32(b,pos+8),off=u32(b,pos+12);
                Bytes frame(b.begin()+off,b.begin()+off+size);
                if(png(frame))htmlImage(atlas,"Icon group "+std::to_string(i)+" "+groups[i].label()+" frame "+std::to_string(j),frame);
            }
            icons.push_back(std::move(b));
        }
        for(std::size_t i=1;i<icons.size();++i)
            log<<"Icon group 0 vs "<<i<<": "<<(frames(icons[0])==frames(icons[i])?"byte-exact equal":"different")<<"\n";
        log<<"Candidate: group 0 ("<<groups.front().label()<<"); visual selection pending.\n";
        atlas<<"</section><h2>PNG resources</h2><section>\n";
        Names types;
        if(!EnumResourceTypesW(m.h,addType,reinterpret_cast<LONG_PTR>(&types))||types.failed)throw std::runtime_error("type enumeration failed");
        std::size_t count=0,total=0,uniqueBytes=0;
        std::map<Bytes,std::size_t> unique;
        for(const auto& t:types.v)for(const auto& n:names(m.h,t.ptr())){
            auto b=read(m.h,t.ptr(),n.ptr());
            log<<"Resource "<<t.label()<<"/"<<n.label()<<" bytes="<<b.size();
            if(png(b)||(t.numeric&&t.id==2)){
                log<<" graphics_"<<count;
                total+=b.size();
                auto [it,inserted]=unique.emplace(b,count);
                if(inserted)uniqueBytes+=b.size();else log<<" duplicate_of="<<it->second;
                catalog<<count<<'\t'<<t.label()<<'\t'<<n.label()<<'\t'<<b.size();
                if(png(b)){
                    auto p=inspectPng(b);
                    log<<" "<<p.width<<"x"<<p.height<<" depth="<<p.depth<<" color="<<p.color<<" interlace="<<p.interlace<<" IDAT="<<p.idat;
                    catalog<<'\t'<<p.width<<'\t'<<p.height<<'\t'<<p.depth<<'\t'<<p.color<<'\t'<<p.interlace<<'\t'<<p.idat;
                    htmlImage(atlas,"graphics_"+std::to_string(count)+" "+t.label()+"/"+n.label(),b);
                }else catalog<<"\t\t\t\t\t\t";
                catalog<<'\t';if(!inserted)catalog<<it->second;catalog<<'\n';
                array(header,"graphics_"+std::to_string(count),b);
                save(out/(L"graphics_"+std::to_wstring(count)+(png(b)?L".png":L".dib")),b);
                ++count;
            }
            log<<"\n";
        }
        header<<"}\n";atlas<<"</section></html>\n";
        log<<"Image resources captured: "<<count<<"\n";
        log<<"Unique byte payloads: "<<unique.size()<<"; raw bytes: "<<total<<"; unique bytes: "<<uniqueBytes<<"; exact dedup savings: "<<total-uniqueBytes<<"\n";
        if(!header||!log||!atlas||!catalog)throw std::runtime_error("inventory write failed");
        std::cout<<"Icon groups: "<<groups.size()<<"; PNG/bitmap resources: "<<count<<"\n";
        return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
