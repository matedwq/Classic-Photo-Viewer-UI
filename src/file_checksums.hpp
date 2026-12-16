#pragma once
#include "checksums.hpp"
#include <filesystem>
#include <functional>
#include <optional>
#include <stop_token>
namespace cpv {
// Native Windows identity plus version metadata, captured on the same
// read-only handle that supplied the viewed bytes. No last-access timestamp
// comparison: reads may cause OS-managed access-time updates.
struct FileSnapshot {
    std::uint64_t size{},file_index{},created{},modified{},changed{};
    std::uint32_t volume{};
    bool operator==(const FileSnapshot&) const=default;
};
enum class ChecksumStatus { success,cancelled,source_changed,io_error };
struct FileChecksumResult {
    ChecksumStatus status=ChecksumStatus::io_error;
    std::optional<FileChecksums> values;
};
// Callback runs on the calling thread; false requests cancellation.
// The UI must invoke hashing on a worker, not on the message-pump thread.
using ChecksumProgress=std::function<bool(std::uint64_t,std::uint64_t)>;
inline constexpr std::size_t checksum_read_chunk=256u*1024u;
FileSnapshot snapshot_file(const std::filesystem::path& path);
FileChecksumResult checksum_file(const std::filesystem::path& path,
    const FileSnapshot& expected,std::stop_token stop={},const ChecksumProgress& progress={});
}
