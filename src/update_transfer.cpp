#include "update_transfer.hpp"
#include <array>
#include <chrono>
#include <set>

namespace cpv::update {
std::uint64_t transfer(Transport& transport,std::string_view initial,RequestKind kind,
    std::uint64_t limit,std::optional<std::uint64_t> expected,std::stop_token stop,
    const TransferSink& sink,const TransferProgress& progress){
    if(!sink||limit==0||limit>(kind==RequestKind::metadata?max_metadata_bytes:max_setup_bytes)||
        (expected&&(*expected==0||*expected>limit)))throw std::runtime_error("Invalid update transfer bounds.");
    const auto deadline=std::chrono::steady_clock::now()+
        (kind==RequestKind::metadata?std::chrono::seconds(30):std::chrono::seconds(600));
    auto checkpoint=[&]{if(stop.stop_requested())throw Cancelled{};if(std::chrono::steady_clock::now()>deadline)throw std::runtime_error("The update request timed out.");};
    std::string current(initial);std::set<std::string> visited;
    for(unsigned redirects=0;;++redirects){
        checkpoint();
        if(!visited.insert(current).second)throw std::runtime_error("Update redirect loop.");
        const auto url=checked_url(current,kind);
        auto response=transport.get(url,kind,stop);checkpoint();
        if(!response)throw std::runtime_error("No update response.");
        const auto& head=response->head();
        if(head.status==301||head.status==302||head.status==303||head.status==307||head.status==308){
            if(redirects>=max_redirects||head.location.empty())throw std::runtime_error("Too many or incomplete update redirects.");
            // Reject relative and scheme-relative locations instead of guessing
            // an origin. GitHub release-asset redirects use absolute HTTPS URLs.
            (void)checked_url(head.location,kind);current=head.location;continue;
        }
        if(head.status!=200)throw std::runtime_error("The update server returned HTTP "+std::to_string(head.status)+".");
        if(!head.identity_encoding)throw std::runtime_error("Unexpected compressed update response.");
        if(head.content_length&&(*head.content_length>limit||(expected&&*head.content_length!=*expected)))throw std::runtime_error("Update response length does not match the release.");
        std::array<std::uint8_t,64u*1024u> buffer{};std::uint64_t total=0;
        for(;;){
            checkpoint();const auto count=response->read(buffer,stop);checkpoint();
            if(count>buffer.size())throw std::runtime_error("Invalid native update read size.");
            if(count==0)break;
            if(count>limit-total||(expected&&count>*expected-total))throw std::runtime_error("Update download exceeds the declared size.");
            sink(std::span<const std::uint8_t>(buffer.data(),count));total+=count;
            if(progress)progress(total);
        }
        if((expected&&total!=*expected)||(head.content_length&&total!=*head.content_length))throw std::runtime_error("The update download is incomplete.");
        return total;
    }
}
std::string fetch_metadata(Transport& transport,std::stop_token stop){
    std::string body;body.reserve(16384);
    transfer(transport,latest_url,RequestKind::metadata,max_metadata_bytes,std::nullopt,stop,
        [&](std::span<const std::uint8_t> bytes){body.append(reinterpret_cast<const char*>(bytes.data()),bytes.size());});
    return body;
}
}
