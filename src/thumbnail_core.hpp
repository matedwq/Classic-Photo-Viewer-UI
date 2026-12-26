#pragma once
#include "bmp.hpp"
#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <vector>

namespace cpv {
enum class ThumbnailFailure { invalid, unsupported, budget, cancelled, stream, busy, timeout };
class ThumbnailError : public std::runtime_error {
    ThumbnailFailure reason_;
public:
    ThumbnailError(ThumbnailFailure reason,const char* message):std::runtime_error(message),reason_(reason){}
    ThumbnailFailure reason() const noexcept{return reason_;}
};

// Admission limits, not a promise about total process RSS. Native codecs retain
// their own checked allocation/work limits. The COM admission queue permits
// at most two concurrent decodes; waiting requests hold no input raster.
struct ThumbnailLimits {
    std::uint64_t input_bytes=64ULL*1024*1024;
    std::uint64_t source_pixels=16ULL*1024*1024;
    // Coded JPEG or metadata-only unselected BMFF/TIFF master. The field
    // also bounds large originals when a separately bounded preview is used.
    std::uint64_t jpeg_coded_pixels=64ULL*1024*1024;
    std::uint64_t decode_work_pixels=256ULL*1024*1024;
    std::uint64_t resize_taps=64ULL*1024*1024;
    std::uint32_t source_axis=65536;
    std::uint32_t output_edge=1024;
    std::uint32_t frames=64;
    std::uint32_t metadata_entries=4096;
    // GIF and WebP index the container but decode only one frame.
    std::uint32_t indexed_frames=4096;
    // Opt in only for validated opaque row-addressable images. The general
    // compressed-input budget and nested COM requests keep their existing limits.
    bool large_flat_stream=false;
};
struct ThumbnailCancellation {
    bool (*requested)(void*) noexcept=nullptr;
    void* context=nullptr;
    void check() const;
};
struct ThumbnailSize {std::uint32_t width{},height{};};
// Top-down PREMULTIPLIED BGRA8, without padding/adornments. This intentionally
// has a distinct type from Image, whose native codec contract is straight BGRA.
struct ThumbnailBitmap {
    std::uint32_t width{},height{};
    std::vector<std::uint8_t> pixels;
    bool has_alpha{};
};
ThumbnailSize thumbnail_size(std::uint32_t width,std::uint32_t height,
    std::uint32_t requested_edge,const ThumbnailLimits& limits={});
// EXIF orientation 1..8. Container-native transforms already applied by a
// decoder use orientation=1. No upscale, artificial square, or source mutation.
ThumbnailBitmap make_thumbnail(const Image& source,std::uint32_t requested_edge,
    unsigned orientation=1,const ThumbnailLimits& limits={},
    ThumbnailCancellation cancellation={});

// Reuse the decoder's storage when no orientation or resampling is required.
ThumbnailBitmap finish_thumbnail(Image&& source,std::uint32_t requested_edge,unsigned orientation,
    const ThumbnailLimits& limits,ThumbnailCancellation cancellation);

struct ThumbnailReadResult {std::size_t bytes{};bool end{};};
class ThumbnailInputStream {
public:
    virtual ~ThumbnailInputStream()=default;
    // A successful size query is an exact logical length. False means unknown.
    virtual bool length(std::uint64_t& bytes)=0;
    virtual void rewind()=0;
    // Optional absolute seek for camera containers with a footer directory.
    virtual bool seek(std::uint64_t){return false;}
    virtual ThumbnailReadResult read(std::span<std::uint8_t> output)=0;
};
// Reads the supplied stream only. A lying size/count, no-progress read, early
// EOF, growing stream, or extra data beyond the budget fails explicitly
// for full snapshots. Known oversized RAW and Photoshop streams allow a
// bounded prefix through the camera JPEG or Photoshop image resources.
// The optional 16-byte signature must have been read from this same
// stream. Preview and single-raster paths may reuse it.
std::vector<std::uint8_t> read_thumbnail_input(ThumbnailInputStream& stream,
    const ThumbnailLimits& limits={},ThumbnailCancellation cancellation={},
    std::span<const std::uint8_t> signature={});
} // namespace cpv
