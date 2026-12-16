#include "update_core.hpp"
#include <algorithm>
#include <charconv>
#include <map>
#include <stdexcept>
#include <utility>
#include <vector>

namespace cpv::update {
namespace {
[[noreturn]] void invalid(const char* message){throw std::runtime_error(message);}
bool digit(char c){return c>='0'&&c<='9';}
bool lower_hex(char c){return digit(c)||(c>='a'&&c<='f');}
struct Json {
    enum class Kind { null_value,boolean,number,string,array,object } kind=Kind::null_value;
    bool boolean{};
    std::string text;
    std::vector<Json> array;
    std::map<std::string,Json,std::less<>> object;
};
class Parser {
public:
    explicit Parser(std::string_view input):input_(input){
        if(input.empty()||input.size()>max_metadata_bytes)invalid("Update response size is invalid.");
    }
    Json parse(){auto result=value(0);space();if(at_!=input_.size())invalid("Trailing update JSON data.");return result;}
private:
    std::string_view input_;
    std::size_t at_{},nodes_{};
    void space(){while(at_<input_.size()&&(input_[at_]==' '||input_[at_]=='\t'||input_[at_]=='\r'||input_[at_]=='\n'))++at_;}
    char take(){if(at_==input_.size())invalid("Truncated update JSON.");return input_[at_++];}
    void expect(char c){if(take()!=c)invalid("Malformed update JSON.");}
    void literal(std::string_view s){if(input_.substr(at_,s.size())!=s)invalid("Malformed update JSON literal.");at_+=s.size();}
    std::uint32_t hex4(){
        std::uint32_t n=0;
        for(unsigned i=0;i<4;++i){const char c=take();unsigned d;if(digit(c))d=static_cast<unsigned>(c-'0');else if(c>='a'&&c<='f')d=static_cast<unsigned>(c-'a'+10);else if(c>='A'&&c<='F')d=static_cast<unsigned>(c-'A'+10);else invalid("Malformed Unicode escape.");n=(n<<4)|d;}
        return n;
    }
    static void append_utf8(std::string& out,std::uint32_t cp){
        if(cp<=0x7f)out.push_back(static_cast<char>(cp));
        else if(cp<=0x7ff){out.push_back(static_cast<char>(0xc0|(cp>>6)));out.push_back(static_cast<char>(0x80|(cp&63)));}
        else if(cp<=0xffff){out.push_back(static_cast<char>(0xe0|(cp>>12)));out.push_back(static_cast<char>(0x80|((cp>>6)&63)));out.push_back(static_cast<char>(0x80|(cp&63)));}
        else {out.push_back(static_cast<char>(0xf0|(cp>>18)));out.push_back(static_cast<char>(0x80|((cp>>12)&63)));out.push_back(static_cast<char>(0x80|((cp>>6)&63)));out.push_back(static_cast<char>(0x80|(cp&63)));}
    }
    std::string string(){
        expect('"');std::string out;
        for(;;){
            const auto c=static_cast<unsigned char>(take());
            if(c=='"')break;
            if(c<0x20)invalid("Control byte in update JSON string.");
            if(c=='\\'){
                const char escape=take();
                switch(escape){
                case '"':out+='"';break;case '\\':out+='\\';break;case '/':out+='/';break;
                case 'b':out+='\b';break;case 'f':out+='\f';break;case 'n':out+='\n';break;case 'r':out+='\r';break;case 't':out+='\t';break;
                case 'u':{
                    auto cp=hex4();
                    if(cp>=0xd800&&cp<=0xdbff){expect('\\');expect('u');const auto low=hex4();if(low<0xdc00||low>0xdfff)invalid("Unpaired update JSON surrogate.");cp=0x10000+((cp-0xd800)<<10)+(low-0xdc00);}
                    else if(cp>=0xdc00&&cp<=0xdfff)invalid("Unpaired update JSON surrogate.");
                    append_utf8(out,cp);break;
                }
                default:invalid("Unknown update JSON escape.");
                }
            }else if(c<0x80)out.push_back(static_cast<char>(c));
            else {
                unsigned count;std::uint32_t cp,min;
                if(c>=0xc2&&c<=0xdf){count=1;cp=c&31;min=0x80;}
                else if(c>=0xe0&&c<=0xef){count=2;cp=c&15;min=0x800;}
                else if(c>=0xf0&&c<=0xf4){count=3;cp=c&7;min=0x10000;}
                else invalid("Invalid UTF-8 in update JSON.");
                for(unsigned i=0;i<count;++i){const auto next=static_cast<unsigned char>(take());if((next&0xc0)!=0x80)invalid("Invalid UTF-8 continuation.");cp=(cp<<6)|(next&63);}
                if(cp<min||cp>0x10ffff||(cp>=0xd800&&cp<=0xdfff))invalid("Invalid UTF-8 scalar.");
                append_utf8(out,cp);
            }
            if(out.size()>128u*1024u)invalid("Update JSON string exceeds limit.");
        }
        return out;
    }
    Json number(){
        const auto start=at_;
        if(input_[at_]=='-')++at_;
        if(at_==input_.size())invalid("Truncated update JSON number.");
        if(input_[at_]=='0')++at_;
        else {if(input_[at_]<'1'||input_[at_]>'9')invalid("Invalid update JSON number.");while(at_<input_.size()&&digit(input_[at_]))++at_;}
        if(at_<input_.size()&&input_[at_]=='.'){++at_;const auto first=at_;while(at_<input_.size()&&digit(input_[at_]))++at_;if(first==at_)invalid("Invalid JSON fraction.");}
        if(at_<input_.size()&&(input_[at_]=='e'||input_[at_]=='E')){++at_;if(at_<input_.size()&&(input_[at_]=='+'||input_[at_]=='-'))++at_;const auto first=at_;while(at_<input_.size()&&digit(input_[at_]))++at_;if(first==at_)invalid("Invalid JSON exponent.");}
        if(at_-start>64)invalid("Update JSON number exceeds limit.");
        Json result;result.kind=Json::Kind::number;result.text=std::string(input_.substr(start,at_-start));return result;
    }
    Json value(unsigned depth){
        space();if(depth>16||++nodes_>8192)invalid("Update JSON complexity exceeds limit.");
        if(at_==input_.size())invalid("Truncated update JSON value.");
        Json result;
        const auto c=input_[at_];
        if(c=='"'){result.kind=Json::Kind::string;result.text=string();}
        else if(c=='n')literal("null");
        else if(c=='t'||c=='f'){result.kind=Json::Kind::boolean;result.boolean=c=='t';literal(c=='t'?"true":"false");}
        else if(c=='-'||digit(c))return number();
        else if(c=='['){
            ++at_;result.kind=Json::Kind::array;space();if(at_<input_.size()&&input_[at_]==']'){++at_;return result;}
            for(;;){if(result.array.size()>=1024)invalid("Update JSON array exceeds limit.");result.array.push_back(value(depth+1));space();const char end=take();if(end==']')break;if(end!=',')invalid("Malformed update JSON array.");}
        }else if(c=='{'){
            ++at_;result.kind=Json::Kind::object;space();if(at_<input_.size()&&input_[at_]=='}'){++at_;return result;}
            for(;;){space();if(result.object.size()>=1024)invalid("Update JSON object exceeds limit.");auto key=string();space();expect(':');auto v=value(depth+1);if(!result.object.emplace(std::move(key),std::move(v)).second)invalid("Duplicate update JSON key.");space();const char end=take();if(end=='}')break;if(end!=',')invalid("Malformed update JSON object.");}
        }else invalid("Malformed update JSON value.");
        return result;
    }
};
const Json& member(const Json& object,std::string_view name,Json::Kind type){
    if(object.kind!=Json::Kind::object)invalid("Expected an update JSON object.");
    const auto it=object.object.find(name);if(it==object.object.end()||it->second.kind!=type)invalid("Required update JSON field is missing or has the wrong type.");return it->second;
}
std::uint64_t integer(const Json& object,std::string_view key){
    const auto& value=member(object,key,Json::Kind::number).text;
    std::uint64_t number=0;const auto result=std::from_chars(value.data(),value.data()+value.size(),number);
    if(result.ec!=std::errc{}||result.ptr!=value.data()+value.size()||value.empty()||value[0]=='-')invalid("Invalid unsigned update JSON integer.");
    return number;
}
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
    const auto root=Parser(json).parse();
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
