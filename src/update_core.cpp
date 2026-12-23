#include "json_reader.hpp"
#include "update_core.hpp"
#include <algorithm>
#include <charconv>
#include <map>
#include <stdexcept>
#include <utility>
#include <vector>

namespace cpv::update {
namespace {
using json::digit;
using json::invalid;
using json::Json;
using json::Parser;
using json::member;
using json::integer;
bool lower_hex(char c){return digit(c)||(c>='a'&&c<='f');}
}
Version parse_version(std::string_view text){
    if(text.empty()||text.size()>23)invalid("Invalid release version.");
    Version version;unsigned count=0;std::size_t at=0;
    while(at<text.size()){
        if(count==4)invalid("Too many release version components.");
        const auto end=text.find('.',at);const auto stop=end==std::string_view::npos?text.size():end;
        const auto part=text.substr(at,stop-at);if(part.empty()||part.size()>5||(part.size()>1&&part[0]=='0')||!std::all_of(part.begin(),part.end(),digit))invalid("Noncanonical release version.");
        unsigned n=0;const auto result=std::from_chars(part.data(),part.data()+part.size(),n);if(result.ec!=std::errc{}||n>65535)invalid("Release version component exceeds limit.");version.components[count++]=static_cast<std::uint16_t>(n);
        if(end==std::string_view::npos){at=text.size();break;}at=end+1;if(at==text.size())invalid("Empty release version component.");
    }
    if(count!=3&&count!=4)invalid("Release version requires three or four components.");
    return version;
}
std::string version_string(Version version){
    std::string result;
    for(auto component:version.components){if(!result.empty())result+='.';result+=std::to_string(component);}return result;
}
std::optional<Release> parse_latest_release(std::string_view json,Version current){
    const auto root=Parser(json,max_metadata_bytes).parse();
    if(member(root,"draft",Json::Kind::boolean).boolean||member(root,"prerelease",Json::Kind::boolean).boolean)invalid("The latest release is not a published stable release.");
    const auto& tag=member(root,"tag_name",Json::Kind::string).text;const auto version=parse_version(tag);
    if(member(root,"html_url",Json::Kind::string).text!=std::string(repository_url)+"/releases/tag/"+tag)invalid("The release belongs to a different repository.");
    if(integer(root,"id")==0)invalid("Invalid release identity.");
    // A valid older release can predate Setup. Do not require or download an
    // asset until the four-component version comparison establishes an update.
    if(version<=current)return std::nullopt;
    const auto& assets=member(root,"assets",Json::Kind::array).array;if(assets.size()>64)invalid("Too many release assets.");
    std::optional<Release> release;
    for(const auto& asset:assets){
        const auto& name=member(asset,"name",Json::Kind::string).text;
        if(name!=setup_name)continue;
        if(release)invalid("Duplicate Windows x64 Setup asset.");
        if(member(asset,"state",Json::Kind::string).text!="uploaded")invalid("Setup upload is not complete.");
        const auto bytes=integer(asset,"size"),id=integer(asset,"id");if(bytes<512||bytes>max_setup_bytes||id==0)invalid("Setup size or identity is invalid.");
        const auto& url=member(asset,"browser_download_url",Json::Kind::string).text;
        if(url!=std::string(repository_url)+"/releases/download/"+tag+"/"+std::string(setup_name))invalid("Setup URL is outside the exact release.");
        (void)checked_url(url,RequestKind::asset);
        const auto& digest=member(asset,"digest",Json::Kind::string).text;
        if(digest.size()!=71||digest.substr(0,7)!="sha256:"||!std::all_of(digest.begin()+7,digest.end(),lower_hex))invalid("Setup has no valid SHA256 digest.");
        release=Release{version,tag,url,digest.substr(7),bytes,id};
    }
    if(!release)invalid("This newer release has no Windows x64 Setup asset.");
    return release;
}
HttpsUrl checked_url(std::string_view url,RequestKind kind){
    if(url.empty()||url.size()>8192||!url.starts_with("https://"))invalid("Updates require HTTPS.");
    if(std::any_of(url.begin(),url.end(),[](unsigned char c){return c<=0x20||c>=0x7f||c=='\\'||c=='#';}))invalid("Invalid update URL characters.");
    const auto slash=url.find('/',8);if(slash==std::string_view::npos)invalid("Update URL has no path.");
    const auto host=url.substr(8,slash-8);const auto target=url.substr(slash);
    if(host.empty()||host.find_first_of(":@%")!=std::string_view::npos)invalid("Update URL authority is not allowed.");
    if(kind==RequestKind::metadata){if(url!=latest_url)invalid("Update metadata must come from the exact repository API.");}
    else if(host!="github.com"&&host!="release-assets.githubusercontent.com"&&host!="objects.githubusercontent.com")invalid("Update redirect host is not allowed.");
    return {std::string(host),std::string(target)};
}
bool State::busy() const noexcept{return phase_==Phase::checking||phase_==Phase::downloading||phase_==Phase::starting;}
std::uint64_t State::begin(Operation operation){
    if(busy())invalid("An update operation is already running.");
    if(operation==Operation::download&&(!release_||(phase_!=Phase::available&&!(phase_==Phase::error&&retry_==Operation::download))))invalid("No update is available to download.");
    if(operation==Operation::launch&&(phase_!=Phase::ready&&!(phase_==Phase::error&&retry_==Operation::launch)))invalid("No verified update is ready.");
    operation_=operation;retry_.reset();++generation_;
    if(operation==Operation::check){release_.reset();phase_=Phase::checking;}
    else phase_=operation==Operation::download?Phase::downloading:Phase::starting;
    return generation_;
}
bool State::checked(std::uint64_t generation,std::optional<Release> release){
    if(generation!=generation_||phase_!=Phase::checking)return false;
    release_=std::move(release);phase_=release_?Phase::available:Phase::up_to_date;return true;
}
bool State::downloaded(std::uint64_t generation){if(generation!=generation_||phase_!=Phase::downloading)return false;phase_=Phase::ready;return true;}
bool State::launch_ready(std::uint64_t generation) const noexcept{return generation==generation_&&phase_==Phase::starting;}
bool State::failed(std::uint64_t generation){if(generation!=generation_||!busy())return false;retry_=operation_;phase_=Phase::error;return true;}
void State::cancel() noexcept{++generation_;retry_.reset();phase_=release_?Phase::available:Phase::idle;}
}
