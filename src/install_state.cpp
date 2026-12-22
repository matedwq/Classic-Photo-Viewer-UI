#include "format_registry.hpp"
#include "install_state.hpp"
#include "install_payload.hpp"
#include <algorithm>
#include <stdexcept>
#include <utility>

namespace cpv::install {
namespace {
constexpr unsigned extension_limit=static_cast<unsigned>(registered_formats.size());
// Each extension may own three association values and one thumbnail slot.
// Leave room for shared classes, capabilities, installer keys and rollback.
constexpr unsigned registry_entry_limit=4*extension_limit+128;
[[noreturn]] void invalid(){throw std::invalid_argument("Invalid installer ownership state or recovery journal");}
struct Writer {
    std::vector<std::uint8_t> b;
    Writer(){b.reserve(4096);}
    void u32(std::uint32_t n){for(unsigned i=0;i<4;++i)b.push_back(static_cast<std::uint8_t>(n>>(i*8)));}
    void u64(std::uint64_t n){u32(static_cast<std::uint32_t>(n));u32(static_cast<std::uint32_t>(n>>32));}
    void raw(std::span<const std::uint8_t> v){if(v.size()>state_limit||b.size()>state_limit-v.size())invalid();b.insert(b.end(),v.begin(),v.end());}
    void str(std::string_view s){if(s.size()>32768)invalid();u32(static_cast<std::uint32_t>(s.size()));raw({reinterpret_cast<const std::uint8_t*>(s.data()),s.size()});}
    void wide(std::wstring_view s){
        if(s.size()>32700)invalid();
        u32(static_cast<std::uint32_t>(s.size()));
        for(auto c:s){if(c==0||static_cast<std::uint32_t>(c)>65535)invalid();b.push_back(static_cast<std::uint8_t>(c));b.push_back(static_cast<std::uint8_t>(static_cast<unsigned>(c)>>8));}
    }
    void data(const RegistryData& d,std::size_t limit=65536){if(d.bytes.size()>limit)invalid();u32(d.type);u32(static_cast<std::uint32_t>(d.bytes.size()));raw(d.bytes);}
    void file(const FileRecord& f){if(!safe_leaf(f.name)||!valid_sha256(f.hash)||f.bytes>payload_limit)invalid();wide(f.name);u64(f.bytes);str(f.hash);}
    template<class T,class Fn>void list(const std::vector<T>& values,std::size_t maximum,Fn write){if(values.size()>maximum)invalid();u32(static_cast<std::uint32_t>(values.size()));for(const auto& v:values)write(v);}
    std::vector<std::uint8_t> finish(){const auto h=sha256(b);raw({reinterpret_cast<const std::uint8_t*>(h.data()),h.size()});return std::move(b);}
};
struct Reader {
    std::span<const std::uint8_t> b;std::size_t p=0;
    explicit Reader(std::span<const std::uint8_t> bytes):b(bytes){
        if(b.size()<72||b.size()>state_limit)invalid();
        const auto body=b.first(b.size()-64),tail=b.last(64);const auto h=sha256(body);
        if(!std::equal(h.begin(),h.end(),tail.begin()))invalid();
        b=body;
    }
    void bounds(std::size_t n){if(p>b.size()||n>b.size()-p)invalid();}
    std::uint32_t u32(){bounds(4);std::uint32_t n=0;for(unsigned i=0;i<4;++i)n|=std::uint32_t(b[p++])<<(8*i);return n;}
    std::uint64_t u64(){auto a=u32();return std::uint64_t(a)|(std::uint64_t(u32())<<32);}
    bool flag(){auto n=u32();if(n>1)invalid();return n!=0;}
    std::string str(){auto n=u32();if(n>32768)invalid();bounds(n);std::string s(reinterpret_cast<const char*>(b.data()+p),n);p+=n;return s;}
    std::wstring wide(){auto n=u32();if(n>32700)invalid();bounds(std::size_t(n)*2);std::wstring s;for(std::uint32_t i=0;i<n;++i){auto c=unsigned(b[p])|(unsigned(b[p+1])<<8);p+=2;if(!c)invalid();s.push_back(static_cast<wchar_t>(c));}return s;}
    RegistryData data(std::size_t limit=65536){RegistryData d;d.type=u32();auto n=u32();if(n>limit)invalid();bounds(n);d.bytes.assign(b.begin()+static_cast<std::ptrdiff_t>(p),b.begin()+static_cast<std::ptrdiff_t>(p+n));p+=n;return d;}
    FileRecord file(){FileRecord f;f.name=wide();f.bytes=u64();f.hash=str();if(!safe_leaf(f.name)||!valid_sha256(f.hash)||f.bytes>payload_limit)invalid();return f;}
    template<class Fn>void list(std::size_t maximum,Fn read){auto n=u32();if(n>maximum)invalid();for(std::uint32_t i=0;i<n;++i)read();}
    void end(){if(p!=b.size())invalid();}
};
void state_header(Writer& w,std::string_view magic,std::uint32_t schema=1){w.str(magic);w.u32(schema);}
std::uint32_t state_header(Reader& r,std::string_view magic){if(r.str()!=magic)invalid();return r.u32();}
template<class T>void distinct(const std::vector<T>& v){for(std::size_t i=0;i<v.size();++i)for(std::size_t j=0;j<i;++j)if(v[i]==v[j])invalid();}
void validate_state(const State& s){
    const bool thumbnails=(s.components&thumbnail_component)!=0;
    if(s.directory.empty()||!valid_nonce(s.owner)||(s.schema!=1&&s.schema!=2&&s.schema!=3)||(s.components!=viewer_component&&s.components!=(viewer_component|thumbnail_component))||s.files.size()!=(thumbnails?3u:2u))invalid();
    if(s.files[0].name!=viewer_filename||s.files[1].name!=(s.schema==3?uninstall_filename:setup_filename))invalid();
    if(thumbnails&&s.files[2].name!=thumbnail_filename)invalid();
    if((s.schema==1&&thumbnails)||(!thumbnails&&!s.thumbnail_extensions.empty())||s.thumbnail_extensions.size()>extension_limit||!std::is_sorted(s.thumbnail_extensions.begin(),s.thumbnail_extensions.end()))invalid();
    for(const auto& extension:s.thumbnail_extensions){if(extension.size()<2||extension.size()>16||extension.front()!=L'.')invalid();for(auto c:std::wstring_view(extension).substr(1))if(!((c>=L'a'&&c<=L'z')||(c>=L'0'&&c<=L'9')))invalid();}distinct(s.thumbnail_extensions);
    std::vector<std::pair<std::wstring,std::wstring>> names;
    for(const auto& r:s.registry){if(r.key.empty())invalid();names.emplace_back(r.key,r.name);}distinct(names);distinct(s.created_keys);
}
void validate_journal(const Journal& j){
    if(j.directory.empty()||!valid_nonce(j.nonce)||(j.files.empty()&&j.registry.empty()))invalid();
    std::vector<std::wstring> names;
    for(const auto& f:j.files){if(!safe_leaf(f.name)||(!f.before&&!f.after)||(f.before&&f.before->name!=f.name)||(f.after&&f.after->name!=f.name))invalid();names.push_back(f.name);}distinct(names);
    std::vector<std::pair<std::wstring,std::wstring>> keys;
    for(const auto& r:j.registry){if(r.key.empty())invalid();keys.emplace_back(r.key,r.name);}distinct(keys);distinct(j.created_keys);
}
}
bool valid_nonce(std::string_view v) noexcept {if(v.size()!=32)return false;for(auto c:v)if(!((c>='0'&&c<='9')||(c>='a'&&c<='f')))return false;return true;}
bool safe_leaf(std::wstring_view s) noexcept {
    if(s.empty()||s.size()>180||s==L"."||s==L".."||s.back()==L' '||s.back()==L'.')return false;
    for(auto c:s)if(c<L' '||std::wstring_view(L"\\/:*?\"<>|").find(c)!=std::wstring_view::npos)return false;
    std::wstring stem(s.substr(0,s.find(L'.')));for(auto& c:stem)if(c>=L'a'&&c<=L'z')c-=L'a'-L'A';
    if(stem==L"CON"||stem==L"PRN"||stem==L"AUX"||stem==L"NUL"||stem==L"CLOCK$")return false;
    if(stem.size()==4&&(stem.starts_with(L"COM")||stem.starts_with(L"LPT"))&&stem[3]>=L'1'&&stem[3]<=L'9')return false;
    return true;
}
std::vector<std::uint8_t> encode_state(const State& s){
    validate_state(s);if(s.schema==1)invalid();Writer w;state_header(w,"CPV-INSTALL",s.schema);w.wide(s.directory);w.str(s.owner);for(auto n:s.version)w.u32(n);w.u32(s.components);w.u32(s.associations?1u:0u);
    w.list(s.files,4,[&](const auto& f){w.file(f);});w.list(s.registry,registry_entry_limit,[&](const auto& r){w.wide(r.key);w.wide(r.name);w.data(r.data);});w.list(s.created_keys,registry_entry_limit,[&](const auto& k){w.wide(k);});w.list(s.thumbnail_extensions,extension_limit,[&](const auto& extension){w.wide(extension);});return w.finish();
}
State decode_state(std::span<const std::uint8_t> bytes){
    Reader r(bytes);State s;s.schema=state_header(r,"CPV-INSTALL");if(s.schema!=1&&s.schema!=2&&s.schema!=3)invalid();s.directory=r.wide();s.owner=r.str();for(auto& n:s.version){auto x=r.u32();if(x>65535)invalid();n=static_cast<std::uint16_t>(x);}s.components=r.u32();s.associations=r.flag();
    r.list(4,[&]{s.files.push_back(r.file());});r.list(registry_entry_limit,[&]{RegistryRecord v;v.key=r.wide();v.name=r.wide();v.data=r.data();s.registry.push_back(std::move(v));});r.list(registry_entry_limit,[&]{s.created_keys.push_back(r.wide());});if(s.schema>=2)r.list(extension_limit,[&]{s.thumbnail_extensions.push_back(r.wide());});r.end();validate_state(s);return s;
}
std::vector<std::uint8_t> encode_journal(const Journal& j){
    validate_journal(j);Writer w;state_header(w,"CPV-ROLLBACK");w.wide(j.directory);w.str(j.nonce);w.u32(j.committed?1u:0u);
    w.list(j.files,5,[&](const auto& f){w.wide(f.name);w.u32(f.before?1u:0u);if(f.before)w.file(*f.before);w.u32(f.after?1u:0u);if(f.after)w.file(*f.after);});
    w.list(j.registry,registry_entry_limit,[&](const auto& r){w.wide(r.key);w.wide(r.name);w.u32(r.before?1u:0u);if(r.before)w.data(*r.before,registry_limit(r.key,r.name));w.u32(r.after?1u:0u);if(r.after)w.data(*r.after,registry_limit(r.key,r.name));});
    w.list(j.created_keys,registry_entry_limit,[&](const auto& k){w.wide(k);});return w.finish();
}
Journal decode_journal(std::span<const std::uint8_t> bytes){
    Reader r(bytes);if(state_header(r,"CPV-ROLLBACK")!=1)invalid();Journal j;j.directory=r.wide();j.nonce=r.str();j.committed=r.flag();
    r.list(5,[&]{FileEdit f;f.name=r.wide();if(r.flag())f.before=r.file();if(r.flag())f.after=r.file();j.files.push_back(std::move(f));});
    r.list(registry_entry_limit,[&]{RegistryEdit v;v.key=r.wide();v.name=r.wide();if(r.flag())v.before=r.data(registry_limit(v.key,v.name));if(r.flag())v.after=r.data(registry_limit(v.key,v.name));j.registry.push_back(std::move(v));});
    r.list(registry_entry_limit,[&]{j.created_keys.push_back(r.wide());});r.end();validate_journal(j);return j;
}
}
