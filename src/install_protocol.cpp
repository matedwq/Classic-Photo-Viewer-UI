#include "install_protocol.hpp"
#include <limits>
#include <stdexcept>

namespace cpv::install {
namespace {
[[noreturn]] void invalid(){throw std::invalid_argument("Invalid installer command line");}
std::uint64_t number(std::wstring_view value,std::uint64_t maximum){
    if(value.empty()||value.size()>20)invalid();
    std::uint64_t n=0;
    for(auto c:value){if(c<L'0'||c>L'9'||n>(maximum-static_cast<unsigned>(c-L'0'))/10)invalid();n=n*10+static_cast<unsigned>(c-L'0');}
    return n;
}
void text(std::wstring_view value){
    if(value.empty()||value.size()>32700)invalid();
    for(auto c:value)if(c==0||c<L' ')invalid();
}
}
bool valid_sha256(std::string_view value) noexcept {
    if(value.size()!=64)return false;
    for(auto c:value)if(!((c>='0'&&c<='9')||(c>='a'&&c<='f')))return false;
    return true;
}
bool valid_ready_event(std::wstring_view value) noexcept {
    if(!value.starts_with(ready_event_prefix)||value.size()!=ready_event_prefix.size()+32)return false;
    for(auto c:value.substr(ready_event_prefix.size()))if(!((c>=L'0'&&c<=L'9')||(c>=L'a'&&c<=L'f')))return false;
    return true;
}
std::string staging_marker(std::string_view token,std::string_view hash){
    if(token.size()!=32||!valid_sha256(std::string(token)+std::string(token))||!valid_sha256(hash))invalid();
    return "CPV-UPDATE-STAGING-1\n"+std::string(token)+'\n'+std::string(hash)+'\n';
}
Version parse_version(std::string_view s){
    Version v{};std::size_t p=0;
    for(std::size_t i=0;i<v.size();++i){
        if(p==s.size())invalid();
        unsigned n=0;auto begin=p;
        while(p<s.size()&&s[p]!='.'){
            if(s[p]<'0'||s[p]>'9'||n>(65535u-static_cast<unsigned>(s[p]-'0'))/10)invalid();
            n=n*10+static_cast<unsigned>(s[p++]-'0');
        }
        if(p==begin||(p-begin>1&&s[begin]=='0'))invalid();
        v[i]=static_cast<std::uint16_t>(n);
        if(i+1<v.size()){if(p==s.size()||s[p++]!='.')invalid();}
        else if(p!=s.size())invalid();
    }
    return v;
}
std::string version_string(const Version& v){
    return std::to_string(v[0])+'.'+std::to_string(v[1])+'.'+std::to_string(v[2])+(v[3]?"."+std::to_string(v[3]):"");
}
std::wstring quote_argument(std::wstring_view value){
    if(value.find(L'\0')!=std::wstring_view::npos)invalid();
    std::wstring out=L"\"";std::size_t slashes=0;
    for(auto c:value){
        if(c==L'\\'){++slashes;continue;}
        if(c==L'\"'){out.append(slashes*2+1,L'\\');out+=c;}
        else {out.append(slashes,L'\\');out+=c;}
        slashes=0;
    }
    out.append(slashes*2,L'\\');out+=L'\"';return out;
}
std::optional<ViewerCleanupRequest> parse_viewer_cleanup_arguments(std::span<const std::wstring> args){
    if(args.empty()||args[0]!=viewer_cleanup_switch)return std::nullopt;
    if(args.size()!=13&&args.size()!=15)invalid();
    ViewerCleanupRequest r;unsigned seen=0;
    for(std::size_t i=1;i<args.size();i+=2){
        const auto& name=args[i];const auto& value=args[i+1];text(value);unsigned bit=0;
        if(name==L"--setup-pid"){bit=1;r.setup_pid=static_cast<std::uint32_t>(number(value,std::numeric_limits<std::uint32_t>::max()));}
        else if(name==L"--setup-created"){bit=2;r.setup_created=number(value,std::numeric_limits<std::uint64_t>::max());}
        else if(name==L"--setup-sha256"||name==L"--staging-token"){
            std::string ascii;for(auto c:value){if(c>127)invalid();ascii+=static_cast<char>(c);}
            if(name==L"--setup-sha256"){bit=4;if(!valid_sha256(ascii))invalid();r.setup_sha256=std::move(ascii);}
            else{bit=8;if(ascii.size()!=32||!valid_sha256(ascii+ascii))invalid();r.staging_token=std::move(ascii);}
        }
        else if(name==L"--cleanup-ready-event"){bit=16;if(!valid_ready_event(value))invalid();r.ready_event=value;}
        else if(name==L"--cleanup-committed-event"){bit=32;if(!valid_ready_event(value))invalid();r.committed_event=value;}
        else if(name==L"--reopen"){bit=64;r.reopen=value;}
        else invalid();
        if(seen&bit)invalid();
        seen|=bit;
    }
    if((seen&63u)!=63u||!r.setup_pid||!r.setup_created||r.ready_event==r.committed_event)invalid();
    return r;
}
std::vector<std::wstring> viewer_cleanup_arguments(const ViewerCleanupRequest& r){
    auto wide=[](std::string_view s){return std::wstring(s.begin(),s.end());};
    std::vector<std::wstring> args{std::wstring(viewer_cleanup_switch),L"--setup-pid",std::to_wstring(r.setup_pid),L"--setup-created",std::to_wstring(r.setup_created),L"--setup-sha256",wide(r.setup_sha256),L"--staging-token",wide(r.staging_token),L"--cleanup-ready-event",r.ready_event,L"--cleanup-committed-event",r.committed_event};
    if(!r.reopen.empty()){args.emplace_back(L"--reopen");args.push_back(r.reopen);}
    (void)parse_viewer_cleanup_arguments(args);return args;
}
Request parse_arguments(std::span<const std::wstring> args){
    Request r;if(args.empty())return r;
    if(args.size()>24)invalid();
    const auto& action=args[0];
    if(action==L"--install")r.action=Action::install;
    else if(action==L"--repair")r.action=Action::repair;
    else if(action==L"--uninstall")r.action=Action::uninstall;
    else if(action==L"--apply-update")r.action=Action::apply_update;
    else if(action==L"--default-apps")r.action=Action::default_apps;
    else if(action==L"--verify-package")r.action=Action::verify_package;
    else if(action==L"--uninstall-worker")r.action=Action::uninstall_worker;
    else invalid();
    unsigned seen=0;
    for(std::size_t i=1;i<args.size();++i){
        const auto& a=args[i];unsigned bit=0;
        if(a==L"--quiet")bit=1;
        else if(a==L"--no-associations")bit=2;
        else if(a==L"--choose-defaults")bit=4;
        else if(a==L"--target")bit=8;
        else if(a==L"--parent-pid")bit=16;
        else if(a==L"--parent-created")bit=32;
        else if(a==L"--expected-sha256")bit=64;
        else if(a==L"--ready-event")bit=128;
        else if(a==L"--reopen")bit=256;
        else if(a==L"--proceed-event")bit=512;
        else if(a==L"--setup-sha256")bit=1024;
        else if(a==L"--staging-token")bit=2048;
        else if(a==L"--thumbnails")bit=4096;
        else if(a==L"--no-thumbnails")bit=8192;
        else if(a==L"--associations")bit=16384;
        else if(a==L"--directory")bit=32768;
        else if(a==L"--formats")bit=65536;
        else if(a==L"--install-session")bit=131072;
        else invalid();
        if(seen&bit)invalid();
        seen|=bit;
        if(bit==1){r.quiet=true;continue;}
        if(bit==2||bit==16384){if(seen&((2|16384)^bit))invalid();r.associations=bit==16384;r.associations_selected=true;continue;}
        if(bit==4){r.choose_defaults=true;continue;}
        if(bit==4096||bit==8192){if(seen&((4096|8192)^bit))invalid();r.thumbnails=bit==4096;continue;}
        if(++i==args.size())invalid();
        const auto& value=args[i];text(value);
        if(bit==32768){
            if(value.size()<4||value.size()>200||value[1]!=L':'||value[2]!=L'\\')invalid();
            r.directory=value;
        }
        if(bit==65536){
            AssociationSet selected;
            if(value.size()!=selected.size())invalid();
            for(std::size_t j=0;j<value.size();++j){
                if(value[j]!=L'0'&&value[j]!=L'1')invalid();
                selected.set(j,value[j]==L'1');
            }
            r.selected_formats=selected;r.associations=selected.any();r.associations_selected=true;
        }
        if(bit==131072){
            if(!valid_ready_event(value))invalid();
            r.install_session=value;
        }
        if(bit==8)r.target=value;
        if(bit==16)r.parent_pid=static_cast<std::uint32_t>(number(value,std::numeric_limits<std::uint32_t>::max()));
        if(bit==32)r.parent_created=number(value,std::numeric_limits<std::uint64_t>::max());
        if(bit==64){
            for(auto c:value){if(c>127)invalid();r.expected_sha256+=static_cast<char>(c);}
            if(!valid_sha256(r.expected_sha256))invalid();
        }
        if(bit==128){r.ready_event=value;if(!valid_ready_event(value))invalid();}
        if(bit==256)r.reopen=value;
        if(bit==512){r.proceed_event=value;if(!valid_ready_event(value))invalid();}
        if(bit==1024||bit==2048){
            std::string ascii;for(auto c:value){if(c>127)invalid();ascii+=static_cast<char>(c);}
            if(bit==1024){if(!valid_sha256(ascii))invalid();r.setup_sha256=std::move(ascii);}
            else {if(ascii.size()!=32||!valid_sha256(ascii+ascii))invalid();r.staging_token=std::move(ascii);}
        }
    }
    if((seen&(32768|65536|131072))&&r.action!=Action::install)invalid();
    if((seen&65536)&&(seen&(2|16384)))invalid();
    if((seen&131072)&&(!r.quiet||r.choose_defaults||r.directory.empty()))invalid();
    const bool bound=r.action==Action::apply_update||r.action==Action::uninstall_worker;
    if(bound){
        constexpr unsigned required=8|16|32|64|128|512;
        if((seen&required)!=required||!r.parent_pid||!r.parent_created||(seen&(2|4|4096|8192|16384)))invalid();
        if(r.ready_event==r.proceed_event)invalid();
        if(r.action==Action::apply_update){if((seen&(1024|2048))!=(1024|2048))invalid();}
        else if(seen&(1024|2048))invalid();
        if(r.action==Action::uninstall_worker&&(seen&256))invalid();
    }else if(seen&(8|16|32|64|128|256|512|1024|2048))invalid();
    if((seen&(2|4096|8192|16384))&&r.action!=Action::install)invalid();
    if((seen&4)&&r.action!=Action::install&&r.action!=Action::repair)invalid();
    if(r.action==Action::default_apps&&seen)invalid();
    if(r.action==Action::verify_package&&(seen&~1u))invalid();
    if(r.action==Action::verify_package)r.quiet=true;
    return r;
}
}
