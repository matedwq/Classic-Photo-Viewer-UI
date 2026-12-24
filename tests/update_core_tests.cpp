#include "update_core.hpp"
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>
using namespace cpv::update;
namespace {
unsigned checks=0;
void require(bool condition,const char* name){++checks;if(!condition)throw std::runtime_error(name);}
template<class F> void rejected(F&& function,const char* name){bool caught=false;try{function();}catch(const std::exception&){caught=true;}require(caught,name);}
std::string asset(std::string tag="0.0.6.1"){
    return "{\"id\":42,\"name\":\""+std::string(setup_name)+"\",\"state\":\"uploaded\",\"size\":4096,\"digest\":\"sha256:"+std::string(64,'a')+"\",\"browser_download_url\":\"https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/"+tag+"/"+std::string(setup_name)+"\"}";
}
std::string release(std::string tag="0.0.6.1",std::string assets=""){
    if(assets.empty())assets=asset(tag);
    return "{\"id\":12,\"draft\":false,\"prerelease\":false,\"tag_name\":\""+tag+"\",\"html_url\":\"https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/"+tag+"\",\"assets\":["+assets+"]}";
}
std::string replace(std::string value,std::string_view from,std::string_view to){const auto at=value.find(from);if(at==std::string::npos)throw std::runtime_error("test fixture replacement");value.replace(at,from.size(),to);return value;}
}
int main(){try{
    const auto current=parse_version("0.0.5.1");
    require(parse_version("0.0.5")==parse_version("0.0.5.0"),"normalize old three-component version");
    require(parse_version("0.0.5.9")<parse_version("0.0.5.10"),"numeric revision ordering");
    require(parse_version("0.9.8")<parse_version("1.0.0")&&parse_version("1.0.0")==parse_version("1.0.0.0"),"major release boundary");
    require(parse_version("0.9.99")<parse_version("0.10.0"),"numeric minor ordering");
    require(version_string(parse_version("65535.65535.65535.65535"))=="65535.65535.65535.65535","version upper bound");
    for(const auto* text:{"","1","1.2","1.2.3.","1.2.3.4.5","01.2.3","1.02.3","1.2.-3","v1.2.3","1.2.3-rc1","1.2.3+build","65536.0.0","1.2.3.0000"," 1.2.3","1.2.3\n"})rejected([&]{parse_version(text);},"invalid numeric version");
    const auto valid=release();const auto found=parse_latest_release(valid,current);require(found.has_value(),"newer release found");
    require(found->version==parse_version("0.0.6.1")&&found->bytes==4096&&found->asset_id==42&&found->sha256==std::string(64,'a'),"asset identity bound");
    const auto old="{\"id\":1,\"draft\":false,\"prerelease\":false,\"tag_name\":\"0.0.5\",\"html_url\":\"https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.5\"}";
    require(!parse_latest_release(old,current),"old real release without Setup is up to date");
    require(!parse_latest_release(release("0.0.5.1"),current),"same numeric version not reinstalled");
    for(const auto& bad:std::vector<std::string>{
        replace(valid,"\"draft\":false","\"draft\":true"),replace(valid,"\"prerelease\":false","\"prerelease\":true"),
        replace(valid,"\"draft\":false","\"draft\":0"),replace(valid,"\"draft\":false","\"draft\":false,\"draft\":false"),
        replace(valid,"\"draft\":false","\"draft\":false,\"dr\\u0061ft\":false"),
        replace(valid,"\"id\":12","\"id\":0"),replace(valid,"\"id\":12","\"id\":1e2"),
        replace(valid,"\"size\":4096","\"size\":\"4096\""),replace(valid,"\"size\":4096","\"size\":4096.0"),
        replace(valid,"\"size\":4096","\"size\":-1"),replace(valid,"\"size\":4096","\"size\":134217729"),
        replace(valid,"\"size\":4096","\"size\":511"),replace(valid,"\"size\":4096","\"size\":18446744073709551616"),
        replace(valid,"\"state\":\"uploaded\"","\"state\":\"starter\""),
        replace(valid,"sha256:","SHA256:"),replace(valid,std::string(64,'a'),std::string(64,'g')),
        replace(valid,setup_name,"ClassicPhotoViewerSetup-wrong-arch.exe"),
        replace(valid,"/releases/download/0.0.6.1/","/releases/download/0.0.6.2/"),
        replace(valid,"https://github.com/","http://github.com/"),replace(valid,"matedwq/Classic-Photo-Viewer-UI/releases/tag","other/Classic-Photo-Viewer-UI/releases/tag"),
        release("0.0.6.1",asset()+","+asset()),valid+" false",valid.substr(0,valid.size()-1),
        replace(valid,"\"id\":12","\"id\":012"),replace(valid,"\"id\":12","\"id\":NaN"),
        "{\"x\":\"\\uD800\"}","{\"x\":\"\\uDC00\"}","{\"x\":\"\\uD800\\u0041\"}","{\"x\":\"\\q\"}",
        std::string("{\"x\":\"")+char(0xc0)+char(0x80)+"\"}",std::string("{\"x\":\"")+char(0xed)+char(0xa0)+char(0x80)+"\"}",
        std::string(max_metadata_bytes+1,' '),std::string(18,'[')+"0"+std::string(18,']')
    })rejected([&]{parse_latest_release(bad,current);},"malformed or unsupported release metadata");
    const auto unicode=replace(valid,"\"id\":12","\"notes\":\"\\uD83D\\uDE00 "+std::string("\xc2\xa9")+"\",\"id\":12");
    require(parse_latest_release(unicode,current).has_value(),"valid UTF-8 and surrogate pair skipped safely");
    require(checked_url(latest_url,RequestKind::metadata).host=="api.github.com","exact metadata host");
    require(checked_url(found->url,RequestKind::asset).host=="github.com","exact first asset host");
    require(checked_url("https://release-assets.githubusercontent.com/assets/123?sig=a%2Fb",RequestKind::asset).target=="/assets/123?sig=a%2Fb","signed CDN query retained");
    require(checked_url("https://objects.githubusercontent.com/a",RequestKind::asset).host=="objects.githubusercontent.com","legacy GitHub release host");
    for(const auto* url:{"http://github.com/a","https://github.com.evil.example/a","https://github.com@evil.example/a","https://evil.example@github.com/a","https://github.com:443/a","https://github.com:80/a","https://github.com/a#fragment","https://github.com\\evil/a","https://127.0.0.1/a","//github.com/a","/a","https://github.com/a\r\nx: y","https://github.com"})rejected([&]{checked_url(url,RequestKind::asset);},"unsafe URL");
    rejected([&]{checked_url("https://api.github.com/repos/other/repo/releases/latest",RequestKind::metadata);},"different API repository");
    rejected([&]{checked_url("https://github.com/a",RequestKind::metadata);},"metadata host redirect blocked");
    State state;require(state.phase()==Phase::idle&&!state.busy(),"initial state performs no request");
    rejected([&]{state.begin(Operation::download);},"download before check blocked");
    rejected([&]{state.begin(Operation::launch);},"reload before verified download blocked");
    auto token=state.begin(Operation::check);require(state.busy()&&state.phase()==Phase::checking,"checking state");
    rejected([&]{state.begin(Operation::check);},"parallel check blocked");
    require(state.checked(token,found)&&state.phase()==Phase::available,"available state");
    token=state.begin(Operation::download);require(!state.downloaded(token-1),"stale completion ignored");
    require(state.failed(token)&&state.retry()==Operation::download,"download retry retains release");
    token=state.begin(Operation::download);require(state.downloaded(token)&&state.phase()==Phase::ready,"verified ready state");
    require(!state.launch_ready(token),"download completion does not launch");
    token=state.begin(Operation::launch);require(state.launch_ready(token),"only explicit reload starts launch");
    require(state.failed(token)&&state.retry()==Operation::launch,"launch failure can retry without redownload");
    token=state.begin(Operation::launch);state.cancel();require(!state.launch_ready(token)&&!state.failed(token),"cancel invalidates pending readiness");
    token=state.begin(Operation::check);state.cancel();require(!state.checked(token,found)&&state.phase()==Phase::idle,"close invalidates stale network result");
    token=state.begin(Operation::check);require(state.checked(token,std::nullopt)&&state.phase()==Phase::up_to_date,"up-to-date state");
    std::cout<<"update_core_tests: "<<checks<<" checks PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<"update_core_tests: "<<e.what()<<'\n';return 1;}}
