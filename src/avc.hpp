#pragma once
#include "heif_direct.hpp"
namespace cpv {
// The last reference includes the coded margins. Applying the SPS display
// crop here would leave motion vectors with the wrong border samples.
struct AvcReference {
    unsigned width{},height{},number{};
    std::array<std::vector<std::uint8_t>,3> planes;
};
HevcVisiblePicture decode_avc_picture(AvcReference* previous,std::span<const std::uint8_t> config,
    std::span<const std::uint8_t> sample,unsigned width,unsigned height,std::uint64_t limit);
// Width and height describe the SPS conformance crop, before HEIF transforms.
HevcVisiblePicture decode_avc_intra(std::span<const std::uint8_t> config,
    std::span<const std::uint8_t> sample,unsigned width,unsigned height,std::uint64_t limit);
Image decode_avci(std::span<const std::uint8_t> file,std::uint64_t limit,unsigned workers=1);
}
