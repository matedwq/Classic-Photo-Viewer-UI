#pragma once
#include "update_core.hpp"
#include <functional>
#include <memory>
#include <span>
#include <stdexcept>
#include <stop_token>

namespace cpv::update {
struct Cancelled:std::runtime_error { Cancelled():std::runtime_error("Update cancelled."){} };
struct ResponseHead {
    unsigned status{};
    std::optional<std::uint64_t> content_length;
    std::string location;
    bool identity_encoding=true;
};
class Response {
public:
    virtual ~Response()=default;
    virtual const ResponseHead& head() const noexcept=0;
    virtual std::size_t read(std::span<std::uint8_t> buffer,std::stop_token stop)=0;
};
class Transport {
public:
    virtual ~Transport()=default;
    virtual std::unique_ptr<Response> get(const HttpsUrl& url,RequestKind kind,std::stop_token stop)=0;
};
using TransferSink=std::function<void(std::span<const std::uint8_t>)>;
using TransferProgress=std::function<void(std::uint64_t)>;
// One shared policy for the real native transport and compile-time test fakes.
// Redirects are never followed by the transport itself. Every hop is validated
// here before any connection, and the exact asset size is enforced while reading.
std::uint64_t transfer(Transport& transport,std::string_view initial,RequestKind kind,
    std::uint64_t limit,std::optional<std::uint64_t> expected,std::stop_token stop,
    const TransferSink& sink,const TransferProgress& progress={});
std::string fetch_metadata(Transport& transport,std::stop_token stop={});
}
