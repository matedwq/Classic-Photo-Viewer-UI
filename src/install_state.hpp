#pragma once
#include "install_protocol.hpp"
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace cpv::install {
inline constexpr std::uint32_t viewer_component=1,thumbnail_component=2;
inline constexpr std::size_t state_limit=2u*1024u*1024u;
// Schema 3 stores the complete ownership record inside one registry
// value. A transaction may contain both its old and its new copy.
inline constexpr std::size_t registry_limit(std::wstring_view key,std::wstring_view name){
    return key==L"Software\\matedwq\\ClassicPhotoViewer"&&name==L"InstallState"?state_limit/4:65536;
}
struct FileRecord {
    std::wstring name;
    std::uint64_t bytes{};
    std::string hash;
    bool operator==(const FileRecord&) const=default;
};
struct RegistryData {
    std::uint32_t type{};
    std::vector<std::uint8_t> bytes;
    bool operator==(const RegistryData&) const=default;
};
struct RegistryRecord {
    std::wstring key,name;
    RegistryData data;
    bool operator==(const RegistryRecord&) const=default;
};
struct State {
    bool operator==(const State&) const=default;
    std::uint32_t schema=2;
    std::wstring directory;
    std::string owner;
    Version version{};
    std::uint32_t components=viewer_component;
    bool associations=true;
    std::vector<std::wstring> thumbnail_extensions;
    std::vector<FileRecord> files;
    std::vector<RegistryRecord> registry;
    std::vector<std::wstring> created_keys;
};
struct FileEdit {
    std::wstring name;
    std::optional<FileRecord> before,after;
};
struct RegistryEdit {
    std::wstring key,name;
    std::optional<RegistryData> before,after;
};
struct Journal {
    std::wstring directory;
    std::string nonce;
    bool committed{};
    std::vector<FileEdit> files;
    std::vector<RegistryEdit> registry;
    std::vector<std::wstring> created_keys;
};
bool valid_nonce(std::string_view value) noexcept;
bool safe_leaf(std::wstring_view name) noexcept;
std::vector<std::uint8_t> encode_state(const State& state);
State decode_state(std::span<const std::uint8_t> bytes);
std::vector<std::uint8_t> encode_journal(const Journal& journal);
Journal decode_journal(std::span<const std::uint8_t> bytes);
}
