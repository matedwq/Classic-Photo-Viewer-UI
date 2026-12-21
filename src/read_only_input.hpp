#pragma once
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <vector>
#include "file_checksums.hpp"
namespace cpv {
// Non-blocking hint. An empty path cancels pending work.
void prefetch_adjacent(const std::filesystem::path& path) noexcept;
inline constexpr std::size_t image_input_limit=256u*1024u*1024u;
// Read-only regular disk file access; no creation, write or delete access.
// The handle is closed before decoding begins.
std::vector<std::uint8_t> read_image_bytes(const std::filesystem::path& path,
                                          std::size_t limit=image_input_limit,FileSnapshot* snapshot=nullptr);
}
