#include "update_network.hpp"
#include <windows.h>
#include <winhttp.h>
#include <algorithm>
#include <charconv>
#include <utility>

namespace cpv::update {
namespace {
[[noreturn]] void network_error(const char* action){throw std::runtime_error(std::string(action)+" (Windows error "+std::to_string(GetLastError())+").");}
void cancelled(std::stop_token stop){if(stop.stop_requested())throw Cancelled{};}
struct InternetHandle {
    HINTERNET value{};
    InternetHandle()=default;
    explicit InternetHandle(HINTERNET v):value(v){}
    InternetHandle(const InternetHandle&)=delete;
    InternetHandle& operator=(const InternetHandle&)=delete;
    ~InternetHandle(){if(value)WinHttpCloseHandle(value);}
};
std::wstring wide_ascii(std::string_view text){return {text.begin(),text.end()};}
std::optional<std::wstring> header(HINTERNET request,DWORD query,std::size_t limit){
    DWORD index=0,bytes=0;
    if(WinHttpQueryHeaders(request,query,WINHTTP_HEADER_NAME_BY_INDEX,nullptr,&bytes,&index))return std::wstring{};
    if(GetLastError()==ERROR_WINHTTP_HEADER_NOT_FOUND)return std::nullopt;
    if(GetLastError()!=ERROR_INSUFFICIENT_BUFFER||bytes>limit*sizeof(wchar_t)||bytes<sizeof(wchar_t))network_error("Invalid update HTTP header");
    std::wstring result(bytes/sizeof(wchar_t),L'\0');index=0;
    if(!WinHttpQueryHeaders(request,query,WINHTTP_HEADER_NAME_BY_INDEX,result.data(),&bytes,&index))network_error("Unable to read update HTTP header");
    result.resize(bytes/sizeof(wchar_t));while(!result.empty()&&result.back()==L'\0')result.pop_back();
    DWORD next_bytes=0;
    if(WinHttpQueryHeaders(request,query,WINHTTP_HEADER_NAME_BY_INDEX,nullptr,&next_bytes,&index)||GetLastError()!=ERROR_WINHTTP_HEADER_NOT_FOUND)throw std::runtime_error("Duplicate update HTTP header.");
    return result;
}
std::string ascii(std::wstring_view input){
    std::string result;result.reserve(input.size());
    for(const auto c:input){if(c<0x20||c>0x7e)throw std::runtime_error("Invalid update HTTP header character.");result.push_back(static_cast<char>(c));}return result;
}
class NativeResponse final:public Response {
public:
    NativeResponse(const HttpsUrl& url,RequestKind kind,std::stop_token stop){
        cancelled(stop);
        session_.value=WinHttpOpen(L"ClassicPhotoViewer-native-update/1",WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,WINHTTP_NO_PROXY_NAME,WINHTTP_NO_PROXY_BYPASS,0);
        if(!session_.value)network_error("Unable to initialize HTTPS");
        if(!WinHttpSetTimeouts(session_.value,5000,5000,5000,5000))network_error("Unable to bound HTTPS timeouts");
        DWORD retries=1;
        if(!WinHttpSetOption(session_.value,WINHTTP_OPTION_CONNECT_RETRIES,&retries,sizeof(retries)))network_error("Unable to bound HTTPS connection retries");
        // TLS 1.2 is available on the minimum supported native platform.
        // Certificate/name/date validation remains at its normal secure defaults.
        DWORD protocols=WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2;
        if(!WinHttpSetOption(session_.value,WINHTTP_OPTION_SECURE_PROTOCOLS,&protocols,sizeof(protocols)))network_error("Unable to enable TLS 1.2");
        const auto host=wide_ascii(url.host),target=wide_ascii(url.target);
        connection_.value=WinHttpConnect(session_.value,host.c_str(),INTERNET_DEFAULT_HTTPS_PORT,0);
        if(!connection_.value)network_error("Unable to connect to update host");
        request_.value=WinHttpOpenRequest(connection_.value,L"GET",target.c_str(),nullptr,WINHTTP_NO_REFERER,WINHTTP_DEFAULT_ACCEPT_TYPES,WINHTTP_FLAG_SECURE);
        if(!request_.value)network_error("Unable to prepare HTTPS request");
        DWORD disabled=WINHTTP_DISABLE_REDIRECTS|WINHTTP_DISABLE_COOKIES|WINHTTP_DISABLE_AUTHENTICATION;
        if(!WinHttpSetOption(request_.value,WINHTTP_OPTION_DISABLE_FEATURE,&disabled,sizeof(disabled)))network_error("Unable to restrict HTTPS features");
        DWORD autologon=WINHTTP_AUTOLOGON_SECURITY_LEVEL_HIGH;
        if(!WinHttpSetOption(request_.value,WINHTTP_OPTION_AUTOLOGON_POLICY,&autologon,sizeof(autologon)))network_error("Unable to disable automatic credentials");
        DWORD header_limit=64u*1024u;
        if(!WinHttpSetOption(request_.value,WINHTTP_OPTION_MAX_RESPONSE_HEADER_SIZE,&header_limit,sizeof(header_limit)))network_error("Unable to bound HTTPS headers");
        const wchar_t* headers=kind==RequestKind::metadata?
            L"Accept: application/vnd.github+json\r\nX-GitHub-Api-Version: 2022-11-28\r\nAccept-Encoding: identity\r\n":
            L"Accept: application/octet-stream\r\nAccept-Encoding: identity\r\n";
        cancelled(stop);
        if(!WinHttpSendRequest(request_.value,headers,static_cast<DWORD>(-1),WINHTTP_NO_REQUEST_DATA,0,0,0))network_error("Unable to send HTTPS request");
        cancelled(stop);
        if(!WinHttpReceiveResponse(request_.value,nullptr))network_error("Unable to receive HTTPS response");
        cancelled(stop);DWORD code=0,bytes=sizeof(code);
        if(!WinHttpQueryHeaders(request_.value,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,WINHTTP_HEADER_NAME_BY_INDEX,&code,&bytes,WINHTTP_NO_HEADER_INDEX))network_error("Unable to read HTTPS status");
        head_.status=code;
        if(const auto length=header(request_.value,WINHTTP_QUERY_CONTENT_LENGTH,32)){
            const auto value=ascii(*length);std::uint64_t n=0;const auto parsed=std::from_chars(value.data(),value.data()+value.size(),n);
            if(value.empty()||!std::all_of(value.begin(),value.end(),[](char c){return c>='0'&&c<='9';})||parsed.ec!=std::errc{}||parsed.ptr!=value.data()+value.size())throw std::runtime_error("Invalid HTTPS content length.");
            head_.content_length=n;
        }
        if(const auto location=header(request_.value,WINHTTP_QUERY_LOCATION,8193))head_.location=ascii(*location);
        if(const auto encoding=header(request_.value,WINHTTP_QUERY_CONTENT_ENCODING,64)){
            auto value=ascii(*encoding);std::transform(value.begin(),value.end(),value.begin(),[](unsigned char c){return static_cast<char>(c>='A'&&c<='Z'?c-'A'+'a':c);});head_.identity_encoding=value=="identity";
        }
    }
    const ResponseHead& head() const noexcept override{return head_;}
    std::size_t read(std::span<std::uint8_t> buffer,std::stop_token stop) override{
        cancelled(stop);if(buffer.size()>MAXDWORD)throw std::runtime_error("HTTPS read size exceeds limit.");DWORD read=0;
        if(!WinHttpReadData(request_.value,buffer.data(),static_cast<DWORD>(buffer.size()),&read))network_error("Unable to read HTTPS data");
        cancelled(stop);return read;
    }
private:
    InternetHandle session_,connection_,request_;
    ResponseHead head_;
};
class NativeTransport final:public Transport {
public:
    std::unique_ptr<Response> get(const HttpsUrl& url,RequestKind kind,std::stop_token stop) override{return std::make_unique<NativeResponse>(url,kind,stop);}
};
}
std::shared_ptr<Transport> native_transport(){return std::make_shared<NativeTransport>();}
}
