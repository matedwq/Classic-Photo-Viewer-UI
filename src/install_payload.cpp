#include "install_payload.hpp"
#include "checksums.hpp"
#include <algorithm>
#include <map>
#include <optional>
#include <stdexcept>
#include <vector>

namespace cpv::install {
namespace {
[[noreturn]] void invalid(){throw std::invalid_argument("Invalid AMD64 executable payload or version resource");}
struct Bytes {
    std::span<const std::uint8_t> b;
    void bounds(std::size_t p,std::size_t n) const {if(p>b.size()||n>b.size()-p)invalid();}
    std::uint16_t u16(std::size_t p) const {bounds(p,2);return static_cast<std::uint16_t>(b[p]|unsigned(b[p+1])<<8);}
    std::uint32_t u32(std::size_t p) const {bounds(p,4);return std::uint32_t(u16(p))|(std::uint32_t(u16(p+2))<<16);}
};
std::size_t align4(std::size_t n){return (n+3)&~std::size_t(3);}
struct VersionReader {
    Bytes data;std::map<std::wstring,std::wstring> strings;unsigned nodes=0;
    struct Block {std::size_t end,value,children;std::uint16_t value_bytes,type;std::wstring key;};
    Block block(std::size_t p,std::size_t limit){
        if(++nodes>128||p>limit||limit-p<6)invalid();
        const auto length=data.u16(p),value_length=data.u16(p+2),type=data.u16(p+4);
        if(length<6||length>limit-p||type>1)invalid();
        const auto end=p+length;std::size_t q=p+6;std::wstring key;
        for(;;){if(q+2>end||key.size()>128)invalid();auto c=data.u16(q);q+=2;if(!c)break;key.push_back(static_cast<wchar_t>(c));}
        auto value=align4(q);auto count=std::size_t(value_length)*(type?2:1);
        if(count>65535||value>end||count>end-value)invalid();
        return {end,value,align4(value+count),static_cast<std::uint16_t>(count),type,std::move(key)};
    }
    void table(std::size_t p,std::size_t limit){
        auto table_block=block(p,limit);
        if(table_block.key.size()!=8||table_block.value_bytes)invalid();
        for(auto c:table_block.key)if(!((c>=L'0'&&c<=L'9')||(c>=L'a'&&c<=L'f')||(c>=L'A'&&c<=L'F')))invalid();
        for(auto q=table_block.children;q<table_block.end;){
            auto b=block(q,table_block.end);if(b.type!=1||b.value_bytes<2||b.children<b.end)invalid();
            std::wstring value;
            for(std::size_t r=0;r<b.value_bytes;r+=2){auto c=data.u16(b.value+r);if(r+2==b.value_bytes){if(c)invalid();}else {if(!c)invalid();value.push_back(static_cast<wchar_t>(c));}}
            auto [it,inserted]=strings.emplace(b.key,value);if(!inserted&&it->second!=value)invalid();
            q=align4(b.end);
        }
    }
    PeIdentity read(){
        auto root=block(0,data.b.size());
        if(root.end!=data.b.size()||root.key!=L"VS_VERSION_INFO"||root.type||root.value_bytes!=52)invalid();
        if(data.u32(root.value)!=0xfeef04bd||data.u32(root.value+4)!=0x00010000)invalid();
        auto version=[&](std::size_t offset){auto a=data.u32(root.value+offset),b=data.u32(root.value+offset+4);return Version{static_cast<std::uint16_t>(a>>16),static_cast<std::uint16_t>(a),static_cast<std::uint16_t>(b>>16),static_cast<std::uint16_t>(b)};};
        PeIdentity out;out.file_version=version(8);out.product_version=version(16);
        bool seen_strings=false;
        for(auto p=root.children;p<root.end;){
            auto child=block(p,root.end);
            if(child.key==L"StringFileInfo"){
                if(seen_strings||child.value_bytes)invalid();
                seen_strings=true;
                for(auto q=child.children;q<child.end;){auto t=block(q,child.end);table(q,child.end);q=align4(t.end);}
            }else if(child.key!=L"VarFileInfo")invalid();
            p=align4(child.end);
        }
        out.original_filename=strings[L"OriginalFilename"];
        out.product_name=strings[L"ProductName"];
        out.company_name=strings[L"CompanyName"];
        if(out.original_filename.empty()||out.product_name.empty())invalid();
        return out;
    }
};
}
std::string sha256(std::span<const std::uint8_t> bytes){ChecksumStream s;s.update(bytes);return s.digest().sha256;}
PeIdentity inspect_pe(std::span<const std::uint8_t> bytes){
    if(bytes.size()<256||bytes.size()>payload_limit)invalid();
    Bytes b{bytes};
    if(b.u16(0)!=0x5a4d)invalid();
    const auto pe=std::size_t(b.u32(0x3c));b.bounds(pe,24);
    if(pe<64||b.u32(pe)!=0x00004550||b.u16(pe+4)!=0x8664)invalid();
    const auto section_count=b.u16(pe+6),optional_size=b.u16(pe+20),characteristics=b.u16(pe+22);
    if(!section_count||section_count>96||optional_size<240||(characteristics&2)==0)invalid();
    const auto opt=pe+24;b.bounds(opt,optional_size);if(b.u16(opt)!=0x20b)invalid();
    const auto entry=b.u32(opt+16),image_size=b.u32(opt+56),headers=b.u32(opt+60),dirs=b.u32(opt+108);
    if(!image_size||!entry||entry>=image_size||headers>bytes.size()||dirs<3||dirs>16)invalid();
    const auto resource_rva=b.u32(opt+128),resource_size=b.u32(opt+132);
    if(!resource_rva||resource_size<16||resource_size>4u*1024u*1024u)invalid();
    struct Section{std::uint32_t rva,size,raw,count;};std::vector<Section> sections;
    const auto start=opt+optional_size;b.bounds(start,std::size_t(section_count)*40);
    if(headers<start+std::size_t(section_count)*40)invalid();
    for(unsigned i=0;i<section_count;++i){auto p=start+i*40u;Section s{b.u32(p+12),std::max(b.u32(p+8),b.u32(p+16)),b.u32(p+20),b.u32(p+16)};
        if(s.rva>image_size||s.size>image_size-s.rva||(s.count&&(s.raw<headers||s.raw>bytes.size()||s.count>bytes.size()-s.raw)))invalid();
        for(const auto& t:sections)if(s.size&&t.size&&s.rva<t.rva+t.size&&t.rva<s.rva+s.size)invalid();
        sections.push_back(s);
    }
    auto offset=[&](std::uint32_t rva,std::uint32_t n)->std::size_t{
        for(const auto& s:sections)if(rva>=s.rva&&rva-s.rva<=s.count&&n<=s.count-(rva-s.rva))return s.raw+(rva-s.rva);
        invalid();
    };
    const auto resource=offset(resource_rva,resource_size);Bytes rb{bytes.subspan(resource,resource_size)};
    auto directory=[&](std::uint32_t p){rb.bounds(p,16);auto count=unsigned(rb.u16(p+12))+rb.u16(p+14);if(count>128)invalid();rb.bounds(std::size_t(p)+16,std::size_t(count)*8);return count;};
    std::optional<std::uint32_t> type;
    for(unsigned i=0,n=directory(0);i<n;++i){auto p=16+i*8u;if(rb.u32(p)==16){if(type)invalid();auto t=rb.u32(p+4);if(!(t&0x80000000u))invalid();type=t&0x7fffffffu;}}
    if(!type)invalid();
    std::optional<PeIdentity> identity;unsigned resources=0;
    for(unsigned i=0,n=directory(*type);i<n;++i){auto p=*type+16+i*8u;auto child=rb.u32(p+4);if(!(child&0x80000000u))invalid();child&=0x7fffffffu;
        for(unsigned j=0,m=directory(child);j<m;++j){
            auto q=child+16+j*8u;auto leaf=rb.u32(q+4);if((leaf&0x80000000u)||++resources>16)invalid();rb.bounds(leaf,16);
            const auto rva=rb.u32(leaf),size=rb.u32(leaf+4);if(size<52||size>65535||rb.u32(leaf+12))invalid();
            VersionReader reader{Bytes{bytes.subspan(offset(rva,size),size)},{},0};auto current=reader.read();
            if(identity&&(identity->file_version!=current.file_version||identity->product_version!=current.product_version||identity->original_filename!=current.original_filename||identity->product_name!=current.product_name||identity->company_name!=current.company_name))invalid();
            identity=std::move(current);
        }
    }
    if(!identity)invalid();
    identity->machine=b.u16(pe+4);identity->subsystem=b.u16(opt+68);identity->is_dll=(characteristics&0x2000)!=0;
    return *identity;
}
void validate_payload(const Payload& payload){
    if(!valid_sha256(payload.expected_sha256)||sha256(payload.bytes)!=payload.expected_sha256)throw std::invalid_argument("Installer payload SHA256 mismatch");
    const auto pe=inspect_pe(payload.bytes);
    const bool thumbnail=payload.filename==thumbnail_filename;
    if((payload.filename!=viewer_filename&&payload.filename!=uninstall_filename&&!thumbnail)||pe.machine!=0x8664||pe.subsystem!=2||pe.is_dll!=thumbnail||pe.file_version!=payload.version||pe.product_version!=payload.version||pe.original_filename!=payload.filename||pe.product_name!=L"Classic Photo Viewer UI"||pe.company_name!=L"matedwq")throw std::invalid_argument("Installer payload product, architecture or version mismatch");
}
}
