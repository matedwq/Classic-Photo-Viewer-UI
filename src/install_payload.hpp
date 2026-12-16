#pragma once
#include "install_protocol.hpp"
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

namespace cpv::install {
inline constexpr std::size_t payload_limit=256u*1024u*1024u;
struct PeIdentity {
    Version file_version{},product_version{};
    std::wstring original_filename,product_name,company_name;
    std::uint16_t machine{},subsystem{};
    bool is_dll{};
};
// Bounds-checked PE32+ AMD64 and VERSIONINFO reader, shared by the native
// installer, build-time embed utility and updater. No image is executed.
PeIdentity inspect_pe(std::span<const std::uint8_t> bytes);
std::string sha256(std::span<const std::uint8_t> bytes);
struct Payload {
    std::span<const std::uint8_t> bytes;
    std::string_view expected_sha256;
    Version version{};
    std::wstring_view filename=viewer_filename;
};
void validate_payload(const Payload& payload);
}
