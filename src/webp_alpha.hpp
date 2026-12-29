#pragma once
#include "bmp.hpp"
#include "webp_container.hpp"
namespace cpv {
class AnimationRows;
// RFC 9649 ALPH payload (one flags byte followed by raw/headerless VP8L).
std::vector<std::uint8_t> decode_webp_alpha(std::span<const std::uint8_t> payload,unsigned width,unsigned height);
Image decode_webp_still_for_display(std::span<const std::uint8_t> bytes,const WebpFrame& frame,bool& partial);
// Decode a single parsed WebP frame, with straight BGRA and optional ALPH.
// No canvas composition, file I/O, ICC processing or production dispatch.
Image decode_webp_frame(std::span<const std::uint8_t> bytes,const WebpFrame& frame,AnimationRows* rows=nullptr);
}
