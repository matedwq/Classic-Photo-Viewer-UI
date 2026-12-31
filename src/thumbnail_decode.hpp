#pragma once
#include "thumbnail_core.hpp"
#include <string_view>
namespace cpv {
class ThumbnailAdmission;
class AnimationRows;
struct ThumbnailDecodeInfo {
    std::string_view format,path;
    std::uint32_t source_width{},source_height{},decoded_width{},decoded_height{};
    unsigned orientation=1,jpeg_denominator=1;
    std::uint64_t admitted_work_pixels{};
};
struct DecodedThumbnail {ThumbnailBitmap bitmap;ThumbnailDecodeInfo info;};
// Detects the immutable stream by signature and reuses the maintained native
// codecs. Selected-image policy: PNG/APNG default image, first GIF/WebP display
// frame, TIFF first image or validated reduced IFD, still HEIF primary or
// validated direct hvc1 thmb item, and still AVIF primary.
// JPEG may use a validated Exif IFD1 preview or the shared reduced IDCT.
// This is thumbnail extraction, not validation of every unselected frame.
DecodedThumbnail decode_thumbnail(std::span<const std::uint8_t> bytes,
    std::uint32_t requested_edge,const ThumbnailLimits& limits={},
    ThumbnailCancellation cancellation={},ThumbnailAdmission* host=nullptr,
    Image* reusableSource=nullptr,AnimationRows* reusableRows=nullptr);
DecodedThumbnail decode_thumbnail_stream(ThumbnailInputStream& stream,std::uint32_t edge,
    const ThumbnailLimits& limits={},ThumbnailCancellation cancellation={},ThumbnailAdmission* host=nullptr);
} // namespace cpv
