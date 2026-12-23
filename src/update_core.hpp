#include "build_architecture.hpp"
#pragma once
#include <array>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace cpv::update {
inline constexpr std::string_view repository_url="https://github.com/matedwq/Classic-Photo-Viewer-UI";
inline constexpr std::string_view latest_url="https://api.github.com/repos/matedwq/Classic-Photo-Viewer-UI/releases/latest";
#if defined(CPV_ARM64)
inline constexpr std::string_view setup_name="ClassicPhotoViewerSetup-arm64.exe";
#else
inline constexpr std::string_view setup_name="ClassicPhotoViewerSetup.exe";
#endif
inline constexpr std::size_t max_metadata_bytes=256u*1024u;
inline constexpr std::uint64_t max_setup_bytes=128u*1024u*1024u;
inline constexpr unsigned max_redirects=4;

struct Version {
    std::array<std::uint16_t,4> components{};
    auto operator<=>(const Version&) const=default;
};
// Releases use three or four canonical decimal components. Comparisons always
// use four numeric components, with an omitted revision interpreted as zero.
Version parse_version(std::string_view text);
std::string version_string(Version version);

struct Release {
    Version version;
    std::string tag,url,sha256;
    std::uint64_t bytes{},asset_id{};
    bool operator==(const Release&) const=default;
};
// Parses the entire bounded JSON document, rejecting duplicate keys, invalid
// UTF-8/escapes, trailing data and excessive nesting. Old releases need no Setup
// asset: 0.0.5 was legitimately published before native Setup existed.
std::optional<Release> parse_latest_release(std::string_view json,Version current);

enum class RequestKind { metadata,asset };
struct HttpsUrl { std::string host,target; };
// HTTPS only, no credentials, fragments, alternate ports or arbitrary hosts.
// The initial asset URL is separately bound to the exact repository/tag/name.
HttpsUrl checked_url(std::string_view url,RequestKind kind);

enum class Phase { idle,checking,up_to_date,available,downloading,ready,starting,error };
enum class Operation { check,download,launch };
class State {
public:
    Phase phase() const noexcept{return phase_;}
    std::uint64_t generation() const noexcept{return generation_;}
    bool busy() const noexcept;
    const std::optional<Release>& release() const noexcept{return release_;}
    std::optional<Operation> retry() const noexcept{return retry_;}
    std::uint64_t begin(Operation operation);
    bool checked(std::uint64_t generation,std::optional<Release> release);
    bool downloaded(std::uint64_t generation);
    bool launch_ready(std::uint64_t generation) const noexcept;
    bool failed(std::uint64_t generation);
    void cancel() noexcept;
private:
    Phase phase_=Phase::idle;
    Operation operation_=Operation::check;
    std::uint64_t generation_{};
    std::optional<Release> release_;
    std::optional<Operation> retry_;
};
}
