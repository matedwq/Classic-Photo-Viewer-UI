#include "update_transfer.hpp"
#include <algorithm>
#include <cstring>
#include <iostream>
#include <stdexcept>
#include <utility>
#include <vector>
using namespace cpv::update;
namespace {
unsigned checks=0;
void require(bool condition,const char* label){++checks;if(!condition)throw std::runtime_error(label);}
template<class F>void rejected(F&& f,const char* label){bool caught=false;try{f();}catch(const std::exception&){caught=true;}require(caught,label);}
struct Spec {ResponseHead head;std::string body;std::size_t chunk=3;std::stop_source* cancel{};bool fail{};};
class FakeResponse final:public Response {
    Spec spec_;std::size_t at_{};
public:
    explicit FakeResponse(Spec spec):spec_(std::move(spec)){}
    const ResponseHead& head()const noexcept override{return spec_.head;}
    std::size_t read(std::span<std::uint8_t> bytes,std::stop_token)override{
        if(spec_.cancel)spec_.cancel->request_stop();
        if(spec_.fail)throw std::runtime_error("fixture interrupted read");
        const auto n=std::min({bytes.size(),spec_.chunk,spec_.body.size()-at_});std::memcpy(bytes.data(),spec_.body.data()+at_,n);at_+=n;return n;
    }
};
class FakeTransport final:public Transport {
public:
    std::vector<Spec> specs;std::vector<HttpsUrl> urls;bool connect_error{};
    std::unique_ptr<Response> get(const HttpsUrl& url,RequestKind,std::stop_token)override{urls.push_back(url);if(connect_error)throw std::runtime_error("fixture certificate/connect failure");if(urls.size()>specs.size())throw std::runtime_error("unexpected fixture request");return std::make_unique<FakeResponse>(specs[urls.size()-1]);}
};
std::string asset_url(){return "https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/0.0.6.1/ClassicPhotoViewerSetup.exe";}
}
int main(){try{
    std::string received;std::vector<std::uint64_t> progress;
    FakeTransport ok;ok.specs={{{302,std::nullopt,"https://release-assets.githubusercontent.com/test?sig=x",true},""},{{200,8,"",true},"01234567"}};
    const auto count=transfer(ok,asset_url(),RequestKind::asset,16,8,{},[&](auto b){received.append(reinterpret_cast<const char*>(b.data()),b.size());},[&](auto n){progress.push_back(n);});
    require(count==8&&received=="01234567"&&ok.urls.size()==2,"bounded redirected stream exact");require(progress==std::vector<std::uint64_t>{3,6,8},"monotonic streamed progress");
    for(const unsigned status:{301u,302u,303u,307u,308u}){
        FakeTransport t;t.specs={{{status,std::nullopt,"https://objects.githubusercontent.com/test",true},""},{{200,std::nullopt,"",true},"abc"}};
        require(transfer(t,asset_url(),RequestKind::asset,8,3,{},[](auto){})==3,"allowed HTTP redirect code");
    }
    for(const auto* target:{"http://github.com/x","https://evil.example/x","https://github.com.evil.example/x","/relative","//github.com/x","https://api.github.com/x"}){
        FakeTransport t;t.specs={{{302,std::nullopt,target,true},""}};
        rejected([&]{transfer(t,asset_url(),RequestKind::asset,8,3,{},[](auto){});},"disallowed redirect");require(t.urls.size()==1,"untrusted redirect never connected");
    }
    FakeTransport loop;loop.specs={{{302,std::nullopt,asset_url(),true},""}};rejected([&]{transfer(loop,asset_url(),RequestKind::asset,8,3,{},[](auto){});},"redirect loop");require(loop.urls.size()==1,"loop detected before next connection");
    FakeTransport hops;for(unsigned i=0;i<6;++i)hops.specs.push_back({{302,std::nullopt,"https://objects.githubusercontent.com/"+std::to_string(i),true},""});rejected([&]{transfer(hops,asset_url(),RequestKind::asset,8,3,{},[](auto){});},"redirect count bound");require(hops.urls.size()==max_redirects+1,"finite redirect requests");
    for(const auto& head:std::vector<ResponseHead>{{404,3,"",true},{403,3,"",true},{500,3,"",true},{206,3,"",true},{200,9,"",true},{200,2,"",true},{200,3,"",false}}){
        FakeTransport t;t.specs={{head,"abc"}};std::size_t writes=0;rejected([&]{transfer(t,asset_url(),RequestKind::asset,8,3,{},[&](auto){++writes;});},"invalid response head");require(writes==0,"invalid head supplies no executable bytes");
    }
    for(const auto* body:{"ab","abcd"}){FakeTransport t;t.specs={{{200,std::nullopt,"",true},body}};rejected([&]{transfer(t,asset_url(),RequestKind::asset,8,3,{},[](auto){});},"short or oversized asset");}
    FakeTransport limited;limited.specs={{{200,std::nullopt,"",true},"abcdef",6}};std::size_t writes=0;rejected([&]{transfer(limited,asset_url(),RequestKind::asset,4,std::nullopt,{},[&](auto){++writes;});},"streaming cap");require(writes==0,"oversized chunk rejected before sink");
    FakeTransport interrupted;interrupted.specs={{{200,3,"",true},"abc",3,nullptr,true}};rejected([&]{transfer(interrupted,asset_url(),RequestKind::asset,8,3,{},[](auto){});},"network interruption");
    FakeTransport offline;offline.connect_error=true;rejected([&]{fetch_metadata(offline);},"certificate/connect error is not ignored");
    std::stop_source stop;stop.request_stop();FakeTransport cancelled;rejected([&]{fetch_metadata(cancelled,stop.get_token());},"cancel before network");require(cancelled.urls.empty(),"cancel before network makes no connection");
    std::stop_source during;FakeTransport active;active.specs={{{200,3,"",true},"abc",3,&during}};writes=0;rejected([&]{transfer(active,asset_url(),RequestKind::asset,8,3,during.get_token(),[&](auto){++writes;});},"cancel during read");require(writes==0,"cancelled read never reaches file");
    FakeTransport metadata;metadata.specs={{{200,2,"",true},"{}"}};require(fetch_metadata(metadata)=="{}"&&metadata.urls[0].host=="api.github.com","metadata exact endpoint");
    FakeTransport large;large.specs={{{200,max_metadata_bytes+1,"",true},"{}"}};rejected([&]{fetch_metadata(large);},"metadata header cap");
    FakeTransport no_sink;rejected([&]{transfer(no_sink,asset_url(),RequestKind::asset,8,3,{},{});},"missing sink invalid");require(no_sink.urls.empty(),"invalid options do not connect");
    std::cout<<"update_transfer_tests: "<<checks<<" checks PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<"update_transfer_tests: "<<e.what()<<'\n';return 1;}}
