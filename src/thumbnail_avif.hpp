#pragma once
#include "thumbnail_core.hpp"

namespace cpv {
struct AvifThumbnailImage {
    Image image; // straight BGRA; selected native transforms are already applied
    std::uint32_t primary_id{},selected_id{},source_width{},source_height{};
    std::uint64_t admitted_work_pixels{};
    bool embedded{};
};
// A direct av01 thmb item is optional. Select the smallest bounded candidate
// that preserves the primary's displayed aspect and alpha presence and can
// supply the requested edge without enlargement. Invalid/unsupported previews
// are never promoted by rewriting pitm; they fall back to a bounded primary.
// Header preflight does not entropy-decode the unselected primary. All actual
// attempts, including a failed optional preview, consume the shared work cap.
AvifThumbnailImage decode_avif_thumbnail(std::span<const std::uint8_t> bytes,
    std::uint32_t requested_edge,const ThumbnailLimits& limits={},
    ThumbnailCancellation cancellation={},unsigned workers=1);
} // namespace cpv
