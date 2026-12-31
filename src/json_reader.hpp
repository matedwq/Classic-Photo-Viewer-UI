#pragma once
#include <string>
#include <string_view>
#include <charconv>
#include <cstdint>
#include <map>
#include <stdexcept>
#include <utility>
#include <vector>

namespace cpv::json {
[[noreturn]] inline void invalid(const char* message){throw std::runtime_error(message);}
inline bool digit(char c){return c>='0'&&c<='9';}
struct Json {
    enum class Kind { null_value,boolean,number,string,array,object } kind=Kind::null_value;
    bool boolean{};
    std::string text;
    std::vector<Json> array;
    std::map<std::string,Json,std::less<>> object;
};
class Parser {
public:
    explicit Parser(std::string_view input,std::size_t limit, std::size_t nodes=8192, unsigned depth=16):input_(input),nodeLimit_(nodes),depthLimit_(depth){
        if(input.empty()||input.size()>limit)invalid("Update response size is invalid.");
    }
    Json parse(){auto result=value(0);space();if(at_!=input_.size())invalid("Trailing update JSON data.");return result;}
private:
    std::string_view input_;
    std::size_t nodeLimit_;
    unsigned depthLimit_;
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
        space();if(depth>depthLimit_||++nodes_>nodeLimit_)invalid("Update JSON complexity exceeds limit.");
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
inline const Json& member(const Json& object,std::string_view name,Json::Kind type){
    if(object.kind!=Json::Kind::object)invalid("Expected an update JSON object.");
    const auto it=object.object.find(name);if(it==object.object.end()||it->second.kind!=type)invalid("Required update JSON field is missing or has the wrong type.");return it->second;
}
inline std::uint64_t integer(const Json& object,std::string_view key){
    const auto& value=member(object,key,Json::Kind::number).text;
    std::uint64_t number=0;const auto result=std::from_chars(value.data(),value.data()+value.size(),number);
    if(result.ec!=std::errc{}||result.ptr!=value.data()+value.size()||value.empty()||value[0]=='-')invalid("Invalid unsigned update JSON integer.");
    return number;
}
}
