#pragma once
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>
namespace cpv {
std::vector<std::uint8_t> recover_tiff_lzw(std::span<const std::uint8_t> input,std::size_t expected);
// TIFF 6.0 LZW, MSB-first, early width change, exact strip output.
// Also accepts legacy least-significant-first streams with late change.
std::vector<std::uint8_t> decode_tiff_lzw(std::span<const std::uint8_t> input,std::size_t expected,bool allowCompleteStrip=false);
}

namespace cpv {
// PDF streams may contain drawing commands, so their decoded size is not known in advance.
std::vector<std::uint8_t> decode_pdf_lzw(std::span<const std::uint8_t>,std::size_t limit,bool early);
}

namespace cpv {
struct TiffLzwByte {std::uint32_t offset;std::uint8_t value;};
// Exact offsets and values of nonzero bytes in a bounded, sparse strip.
std::vector<TiffLzwByte> sparse_tiff_lzw(std::span<const std::uint8_t> input,std::uint64_t expected);
}
