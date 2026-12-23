#include "build_architecture.hpp"
#include "format_registry.hpp"
#include "install_payload.hpp"
#include "install_protocol.hpp"
#include "install_state.hpp"
#include "install_legacy_fixture.hpp"
#include <algorithm>
#include <functional>
#include <iostream>
#include <stdexcept>
#include <vector>
using namespace cpv::install;
namespace {
unsigned checks=0;
void require(bool value,const char* message){++checks;if(!value)throw std::runtime_error(message);}
template<class F>void reject(F&& f,const char* message){bool rejected=false;try{f();}catch(const std::exception&){rejected=true;}require(rejected,message);}
using Bytes=std::vector<std::uint8_t>;
void u16(Bytes& b,std::size_t p,std::uint16_t n){b.at(p)=static_cast<std::uint8_t>(n);b.at(p+1)=static_cast<std::uint8_t>(n>>8);}
void u32(Bytes& b,std::size_t p,std::uint32_t n){u16(b,p,static_cast<std::uint16_t>(n));u16(b,p+2,static_cast<std::uint16_t>(n>>16));}
void align(Bytes& b){while(b.size()%4)b.push_back(0);}
Bytes utf16(std::wstring_view value){Bytes b;for(auto c:value){b.push_back(static_cast<std::uint8_t>(c));b.push_back(static_cast<std::uint8_t>(static_cast<unsigned>(c)>>8));}b.push_back(0);b.push_back(0);return b;}
Bytes block(std::wstring_view key,std::uint16_t type,const Bytes& value,std::initializer_list<Bytes> children={}){
    Bytes b(6);auto name=utf16(key);b.insert(b.end(),name.begin(),name.end());align(b);b.insert(b.end(),value.begin(),value.end());
    for(const auto& c:children){align(b);b.insert(b.end(),c.begin(),c.end());}
    u16(b,0,static_cast<std::uint16_t>(b.size()));u16(b,2,static_cast<std::uint16_t>(type?value.size()/2:value.size()));u16(b,4,type);return b;
}
Bytes fixture(std::wstring_view filename=viewer_filename,bool is_dll=false){
    Bytes fixed(52);u32(fixed,0,0xfeef04bd);u32(fixed,4,0x10000);u32(fixed,12,0x50001);u32(fixed,20,0x50001);u32(fixed,24,0x3f);u32(fixed,32,0x40004);u32(fixed,36,1);
    if(is_dll)u32(fixed,36,2);
    auto table=block(L"040904b0",1,{}, {block(L"OriginalFilename",1,utf16(filename)),block(L"ProductName",1,utf16(L"Classic Photo Viewer UI")),block(L"CompanyName",1,utf16(L"matedwq"))});
    auto version=block(L"VS_VERSION_INFO",0,fixed,{block(L"StringFileInfo",1,{}, {table})});
    Bytes b(0x800);u16(b,0,0x5a4d);u32(b,0x3c,0x80);u32(b,0x80,0x4550);u16(b,0x84,cpv::pe_machine);u16(b,0x86,1);u16(b,0x94,240);u16(b,0x96,is_dll?0x2022:0x22);
    const std::size_t opt=0x98;u16(b,opt,0x20b);u32(b,opt+16,0x1000);u32(b,opt+56,0x2000);u32(b,opt+60,0x200);u16(b,opt+68,2);u32(b,opt+108,16);u32(b,opt+128,0x1000);u32(b,opt+132,0x600);
    const std::size_t section=opt+240;u32(b,section+8,0x600);u32(b,section+12,0x1000);u32(b,section+16,0x600);u32(b,section+20,0x200);
    const std::size_t r=0x200;u16(b,r+14,1);u32(b,r+16,16);u32(b,r+20,0x80000018);u16(b,r+0x18+14,1);u32(b,r+0x28,1);u32(b,r+0x2c,0x80000030);u16(b,r+0x30+14,1);u32(b,r+0x40,1033);u32(b,r+0x44,0x48);u32(b,r+0x48,0x1060);u32(b,r+0x4c,static_cast<std::uint32_t>(version.size()));
    std::copy(version.begin(),version.end(),b.begin()+0x260);return b;
}
}
int main(){try{
    require(parse_version("0.0.5.1")==Version{0,0,5,1},"four-part version");
    require(version_string(Version{1,2,65535,9})=="1.2.65535.9","canonical version text");
    for(auto s:{"", "0.0.5", "0.0.5.1.2", "0.0.05.1", "1.2.3.-1", "1.2.3.65536", "1.2.3.4x", " 1.2.3.4"})reject([&]{parse_version(s);},"invalid version accepted");
    require(quote_argument(L"")==L"\"\"","empty command argument");require(quote_argument(L"C:\\photos\\one two.jpg")==L"\"C:\\photos\\one two.jpg\"","space quoting");
    require(quote_argument(L"x\\")==L"\"x\\\\\"","trailing slash quoting");require(quote_argument(L"a\"b")==L"\"a\\\"b\"","embedded quote");
    require(parse_arguments({}).action==Action::interactive,"interactive default");
    const std::wstring ready=L"Local\\CPV.Update.0123456789abcdef0123456789abcdef",proceed=L"Local\\CPV.Update.1123456789abcdef0123456789abcdef";
    std::vector<std::wstring> arguments={L"--apply-update",L"--target",L"C:\\Photo Viewer\\viewer.exe",L"--parent-pid",L"123",L"--parent-created",L"18446744073709551615",L"--expected-sha256",std::wstring(64,L'a'),L"--ready-event",ready,L"--proceed-event",proceed,L"--reopen",L"C:\\photos\\image one.png",L"--setup-sha256",std::wstring(64,L'b'),L"--staging-token",std::wstring(32,L'c')};
    auto request=parse_arguments(arguments);require(request.parent_pid==123&&request.parent_created==~std::uint64_t(0)&&request.ready_event==ready&&request.proceed_event==proceed&&request.reopen==arguments[14]&&request.setup_sha256==std::string(64,'b')&&request.staging_token==std::string(32,'c'),"bound update request");
    auto network_arguments=arguments;network_arguments[14]=L"\\\\server\\photos\\\u0424\u043e\u0442\u043e \u4e00.png";require(parse_arguments(network_arguments).reopen==network_arguments[14],"Unicode UNC photo remains data");
    for(std::size_t i=1;i<arguments.size();i+=2){auto a=arguments;a.erase(a.begin()+static_cast<std::ptrdiff_t>(i),a.begin()+static_cast<std::ptrdiff_t>(i+2));if(i==13)continue;reject([&]{parse_arguments(a);},"required update argument absent");}
    for(const auto& pair:std::vector<std::pair<std::size_t,std::wstring>>{{4,L"0"},{4,L"4294967296"},{6,L"18446744073709551616"},{8,std::wstring(64,L'A')},{10,L"Global\\CPV.Update.0123456789abcdef0123456789abcdef"},{12,ready},{16,std::wstring(64,L'B')},{18,std::wstring(31,L'c')}}){auto a=arguments;a[pair.first]=pair.second;reject([&]{parse_arguments(a);},"bad binding accepted");}
    for(const auto& extra:{L"--quiet",L"--target",L"--no-associations",L"--sandbox-root",L"--test-registry"}){auto a=arguments;a.emplace_back(extra);a.emplace_back(L"anything");reject([&]{parse_arguments(a);},"unknown, duplicate or action-invalid option");}
    for(auto a:std::vector<std::vector<std::wstring>>{{L"--install",L"--target",L"C:\\other"},{L"--repair"},{L"--repair",L"--quiet"},{L"--repair",L"--no-associations"},{L"--default-apps",L"--quiet"},{L"--install",L"--quiet",L"--quiet"}})reject([&]{parse_arguments(a);},"unsafe option combination");
    require(parse_arguments(std::vector<std::wstring>{L"--install",L"--quiet",L"--no-associations"}).associations==false,"opt-out registration");
    require(!parse_arguments(std::vector<std::wstring>{L"--install"}).thumbnails.has_value(),"unspecified component preserves installed choice");
    require(parse_arguments(std::vector<std::wstring>{L"--install",L"--thumbnails"}).thumbnails==true,"explicit optional component selection");
    require(parse_arguments(std::vector<std::wstring>{L"--install",L"--no-thumbnails"}).thumbnails==false,"explicit optional component opt-out");
    const auto selected=parse_arguments(std::vector<std::wstring>{L"--install",L"--associations"});require(selected.associations&&selected.associations_selected,"explicit association enable");
    for(auto a:std::vector<std::vector<std::wstring>>{{L"--install",L"--thumbnails",L"--no-thumbnails"},{L"--install",L"--no-thumbnails",L"--no-thumbnails"},{L"--repair",L"--thumbnails"},{L"--uninstall",L"--no-thumbnails"},{L"--install",L"--associations",L"--no-associations"}})reject([&]{parse_arguments(a);},"conflicting or action-invalid component choice");
    require(parse_arguments(std::vector<std::wstring>{L"--verify-package",L"--quiet"}).action==Action::verify_package,"quiet package inspection");
    require(staging_marker(std::string(32,'c'),std::string(64,'b'))=="CPV-UPDATE-STAGING-1\n"+std::string(32,'c')+'\n'+std::string(64,'b')+'\n',"canonical staging marker");
    reject([&]{staging_marker(std::string(32,'C'),std::string(64,'b'));},"bad staging marker identity");
    require(!parse_viewer_cleanup_arguments({}),"ordinary blank viewer startup unchanged");
    require(!parse_viewer_cleanup_arguments(std::vector<std::wstring>{L"photo.jpg",std::wstring(viewer_cleanup_switch),L"uninterpreted"}),"ordinary photo startup is not reparsed");
    ViewerCleanupRequest cleanup;cleanup.setup_pid=123;cleanup.setup_created=456;cleanup.setup_sha256=std::string(64,'b');cleanup.staging_token=std::string(32,'c');cleanup.ready_event=ready;cleanup.committed_event=proceed;
    auto cleanup_args=viewer_cleanup_arguments(cleanup);auto decoded_cleanup=parse_viewer_cleanup_arguments(cleanup_args);
    require(decoded_cleanup&&decoded_cleanup->setup_pid==123&&decoded_cleanup->setup_created==456&&decoded_cleanup->setup_sha256==cleanup.setup_sha256&&decoded_cleanup->staging_token==cleanup.staging_token&&decoded_cleanup->ready_event==ready&&decoded_cleanup->committed_event==proceed&&decoded_cleanup->reopen.empty(),"exact deferred-cleanup binding round trip");
    cleanup.reopen=L"\\\\server\\photos\\\u0424\u043e\u0442\u043e \u4e00.png";require(parse_viewer_cleanup_arguments(viewer_cleanup_arguments(cleanup))->reopen==cleanup.reopen,"deferred-cleanup photo remains Unicode UNC data");
    for(std::size_t i=1;i<cleanup_args.size();i+=2){auto a=cleanup_args;a.erase(a.begin()+static_cast<std::ptrdiff_t>(i),a.begin()+static_cast<std::ptrdiff_t>(i+2));reject([&]{parse_viewer_cleanup_arguments(a);},"required cleanup binding absent");}
    for(const auto& value:std::vector<std::pair<std::size_t,std::wstring>>{{2,L"0"},{2,L"4294967296"},{4,L"0"},{4,L"18446744073709551616"},{6,std::wstring(64,L'B')},{8,std::wstring(31,L'c')},{10,L"Global\\CPV.Update.0123456789abcdef0123456789abcdef"},{12,ready}}){auto a=cleanup_args;a[value.first]=value.second;reject([&]{parse_viewer_cleanup_arguments(a);},"invalid deferred-cleanup identity accepted");}
    for(const auto& option:{L"--directory",L"--target",L"--setup-pid",L"--quiet"}){auto a=cleanup_args;a.emplace_back(option);a.emplace_back(L"anything");reject([&]{parse_viewer_cleanup_arguments(a);},"arbitrary, duplicate or unknown cleanup option accepted");}
    reject([&]{parse_arguments(cleanup_args);},"Setup cannot interpret the private viewer cleanup command");
    require(sha256({})=="e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855","known SHA256");
    auto pe=fixture();const auto identity=inspect_pe(pe);require(identity.machine==cpv::pe_machine&&identity.subsystem==2&&!identity.is_dll&&identity.file_version==Version{0,0,5,1}&&identity.product_version==identity.file_version&&identity.original_filename==viewer_filename,"bounded PE identity");
    const auto hash=sha256(pe);validate_payload({pe,hash,{0,0,5,1},viewer_filename});++checks;
    reject([&]{validate_payload({pe,std::string(64,'0'),{0,0,5,1},viewer_filename});},"hash mismatch accepted");reject([&]{validate_payload({pe,hash,{0,0,5,2},viewer_filename});},"version mismatch accepted");reject([&]{validate_payload({pe,hash,{0,0,5,1},setup_filename});},"product filename mismatch accepted");
    for(const auto& mutation:std::vector<std::pair<std::size_t,std::uint32_t>>{{0x3c,0xfffffffc},{0x84,0x14c},{0x84,cpv::pe_machine==0xaa64?0x8664u:0xaa64u},{0x98+56,1},{0x98+128,0x7fffffff},{0x98+132,0xffffffff},{0x188+20,0xffffff00},{0x200+14,0xffff},{0x200+0x4c,0xffff},{0x200+0x48,0xffffff00}}){auto b=pe;u32(b,mutation.first,mutation.second);reject([&]{inspect_pe(b);},"malformed PE accepted");}
    for(std::size_t n:{0u,64u,128u,300u,511u,700u})reject([&]{inspect_pe(std::span(pe).first(n));},"truncated PE accepted");
    auto dll=pe;u16(dll,0x96,0x2022);const auto dh=sha256(dll);reject([&]{validate_payload({dll,dh,{0,0,5,1},viewer_filename});},"DLL accepted as viewer");
    const auto thumbnail=fixture(thumbnail_filename,true);const auto thumbnail_hash=sha256(thumbnail);validate_payload({thumbnail,thumbnail_hash,{0,0,5,1},thumbnail_filename});++checks;
    reject([&]{validate_payload({thumbnail,thumbnail_hash,{0,0,5,2},thumbnail_filename});},"wrong thumbnail version accepted");
    auto not_dll=thumbnail;u16(not_dll,0x96,0x22);reject([&]{validate_payload({not_dll,sha256(not_dll),{0,0,5,1},thumbnail_filename});},"EXE accepted as thumbnail provider");
    std::wstring subset(AssociationSet{}.size(),L'0');subset[1]=L'1';
    const auto machine=parse_arguments(std::vector<std::wstring>{L"--install",L"--directory",L"D:\\Apps\\Фото",L"--formats",subset,L"--quiet"});
    require(machine.directory==L"D:\\Apps\\Фото"&&machine.associations_selected&&machine.selected_formats&&machine.selected_formats->count()==1&&machine.selected_formats->test(1),"machine install options survive quoting");
    for(const auto& invalid:std::vector<std::vector<std::wstring>>{
        {L"--repair",L"--directory",L"C:\\Apps"},{L"--install",L"--directory",L"..\\relative"},
        {L"--install",L"--formats",L"1"},{L"--install",L"--formats",std::wstring(subset.size(),L'x')},
        {L"--install",L"--formats",subset,L"--associations"},{L"--install",L"--no-associations",L"--formats",subset},
        {L"--uninstall",L"--formats",subset},{L"--install",L"--install-session",L"bad"}})
        reject([&]{parse_arguments(invalid);},"invalid machine selection accepted");
    State state;state.directory=L"C:\\Users\\person\\AppData\\Local\\Programs\\ClassicPhotoViewer";state.owner=std::string(32,'a');state.version={0,0,5,1};state.files={{std::wstring(viewer_filename),pe.size(),hash},{std::wstring(setup_filename),pe.size(),hash}};state.registry={{L"Software\\matedwq\\ClassicPhotoViewer",L"InstallOwner",{1,{1,0,0,0}}}};state.created_keys={L"Software\\matedwq\\ClassicPhotoViewer"};
    const auto encoded=encode_state(state);const auto roundtrip=decode_state(encoded);require(roundtrip.schema==2&&roundtrip.directory==state.directory&&roundtrip.owner==state.owner&&roundtrip.files==state.files&&roundtrip.registry==state.registry&&roundtrip.created_keys==state.created_keys,"ownership state round trip");
    const auto legacy_bytes=install_schema1_fixture(state);const auto legacy=decode_state(legacy_bytes);require(legacy.schema==1&&legacy.components==viewer_component&&legacy.thumbnail_extensions.empty()&&legacy.files==state.files&&legacy.registry==state.registry,"frozen schema-1 viewer-only migration input");
    State golden;golden.directory=L"C:\\CPV";golden.owner=std::string(32,'a');golden.version={0,0,5,1};golden.associations=false;golden.files={{std::wstring(viewer_filename),1,std::string(64,'0')},{std::wstring(setup_filename),2,std::string(64,'1')}};
    const auto golden_bytes=install_schema1_fixture(golden);require(golden_bytes.size()==429&&sha256(golden_bytes)=="0be18f49ce4e5242e108b3dcaa8b67f5f1f5f7c17be89ddd4a243df3b8fb2386","schema-1 fixture agrees with independent Python binary authoring");
    reject([&]{encode_state(legacy);},"new writer silently emits a legacy schema");
    auto optional=state;optional.components|=thumbnail_component;optional.files.push_back({std::wstring(thumbnail_filename),thumbnail.size(),thumbnail_hash});optional.thumbnail_extensions={L".avif",L".png"};
    auto compact=optional;compact.schema=3;
    reject([&]{encode_state(compact);},"compact installation accepted full setup");
    compact.files[1].name=uninstall_filename;
    auto restored=decode_state(encode_state(compact));
    require(restored.schema==3&&restored.files==compact.files&&restored.thumbnail_extensions==compact.thumbnail_extensions,"compact ownership round trip");
    auto allFormats=compact;allFormats.thumbnail_extensions.clear();
    for(const auto& format:cpv::registered_formats)if(format.thumbnail_eligible)allFormats.thumbnail_extensions.emplace_back(format.extension);
    std::sort(allFormats.thumbnail_extensions.begin(),allFormats.thumbnail_extensions.end());
    require(decode_state(encode_state(allFormats)).thumbnail_extensions==allFormats.thumbnail_extensions,"all thumbnail extensions round trip");
    auto optional_roundtrip=decode_state(encode_state(optional));require(optional_roundtrip.components==3&&optional_roundtrip.files==optional.files&&optional_roundtrip.thumbnail_extensions==optional.thumbnail_extensions,"schema-2 optional payload and deterministic ownership");
    for(const auto& extensions:std::vector<std::vector<std::wstring>>{{L".png",L".avif"},{L".png",L".png"},{L"png"},{L".PNG"},{L".a\\b"}}){auto bad=optional;bad.thumbnail_extensions=extensions;reject([&]{encode_state(bad);},"invalid owned thumbnail extension set");}
    for(std::size_t i=0;i<encoded.size();i+=7){auto bad=encoded;bad[i]^=1;reject([&]{decode_state(bad);},"state integrity corruption");}
    auto wrong=state;wrong.components|=thumbnail_component;reject([&]{encode_state(wrong);},"component missing its DLL ownership");wrong=optional;wrong.components=viewer_component;reject([&]{encode_state(wrong);},"viewer-only state owns an optional DLL");wrong=state;wrong.registry.push_back(wrong.registry[0]);reject([&]{encode_state(wrong);},"duplicate ownership value");
    Journal journal;journal.directory=state.directory;journal.nonce=state.owner;journal.files={{std::wstring(viewer_filename),state.files[0],state.files[0]}};journal.registry={{state.registry[0].key,state.registry[0].name,std::nullopt,state.registry[0].data}};
    auto jb=encode_journal(journal);auto j=decode_journal(jb);require(j.directory==journal.directory&&j.files.size()==1&&j.files[0].before==j.files[0].after&&!j.registry[0].before&&j.registry[0].after==state.registry[0].data,"recovery journal round trip");
    {
        auto full=allFormats;
        auto rollback=journal;
        full.registry.clear();
        full.created_keys.clear();
        rollback.registry.clear();
        constexpr auto registryLimit=4*cpv::registered_formats.size()+128;
        for(unsigned i=0;i<=registryLimit;++i){
            if(i==registryLimit){
                const auto saved=decode_state(encode_state(full));
                const auto pending=decode_journal(encode_journal(rollback));
                require(saved.registry==full.registry&&saved.created_keys==full.created_keys&&
                        pending.registry.size()==registryLimit&&pending.created_keys==full.created_keys,"full registration and recovery capacity");
            }
            const auto key=L"Software\\Classes\\.test"+std::to_wstring(i);
            full.registry.push_back({key,L"",state.registry.front().data});
            full.created_keys.push_back(key);
            rollback.registry.push_back({key,L"",std::nullopt,state.registry.front().data});
            rollback.created_keys.push_back(key);
        }
        reject([&]{encode_state(full);},"ownership registry limit");
        reject([&]{encode_journal(rollback);},"recovery registry limit");
    }
    auto migration=journal;
    auto& entry=migration.registry.front();
    entry.key=L"Software\\matedwq\\ClassicPhotoViewer";entry.name=L"InstallState";
    entry.before=entry.after=RegistryData{3,Bytes(98304,42)};
    auto rolledBack=decode_journal(encode_journal(migration));
    require(rolledBack.registry[0].after==entry.after&&rolledBack.registry[0].before==entry.before,"large ownership migration");
    entry.key=L"Software\\Other";
    reject([&]{encode_journal(migration);},"ordinary registry value exceeded 64 KiB");
    for(auto leaf:{L"..",L"../escape",L"a\\b",L"file:stream",L"CON",L"nul.exe",L"LPT9.jpg",L"file.",L"file "})require(!safe_leaf(leaf),"unsafe path leaf");
    require(safe_leaf(viewer_filename)&&safe_leaf(L"photo name.exe"),"valid leaf");
    std::cout<<"Native installer protocol, PE/payload identity and ownership journal: "<<checks<<" checks PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
