#pragma once
#include <cstdint>
#include <span>
namespace cpv {
struct Image;
struct HevcVisiblePicture;
// H.266 still pictures. Inspection also works outside the reconstruction subset.
struct VvcStill {
    unsigned width{},height{},depth{},chroma{},profile{},level{},slices{};
};
Image decode_vvic(std::span<const std::uint8_t> bytes,std::uint64_t limit,unsigned workers);
HevcVisiblePicture decode_vvc_intra(std::span<const std::uint8_t> bytes,std::uint64_t limit);
VvcStill inspect_vvc_still(std::span<const std::uint8_t> bytes);
}
