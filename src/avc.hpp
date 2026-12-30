#pragma once
#include "heif_direct.hpp"
namespace cpv {
// AVC image items and independently decodable picture samples only.
// Width and height describe the SPS conformance crop, before HEIF transforms.
HevcVisiblePicture decode_avc_intra(std::span<const std::uint8_t> config,
    std::span<const std::uint8_t> sample,unsigned width,unsigned height,std::uint64_t limit);
Image decode_avci(std::span<const std::uint8_t> file,std::uint64_t limit,unsigned workers=1);
}
