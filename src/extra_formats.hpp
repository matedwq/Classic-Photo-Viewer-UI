#pragma once
#include "bmp.hpp"
#include <string_view>
namespace cpv {
std::vector<std::uint8_t> decompress_zstd(std::span<const std::uint8_t>, unsigned);
struct ExtraImageInfo {
    std::string_view format;
    unsigned width{}, height{};
};
struct TextureStream {
    std::uint64_t length;
    void *context;
    void (*read)(void *, std::uint64_t, std::span<std::uint8_t>);
};
// Try a bounded, independently stored mip level before reading a whole file.
ExtraImageInfo texture_thumbnail(TextureStream, unsigned edge, Image &);
Image decode_pdf_jbig2(std::span<const std::uint8_t>, unsigned width, unsigned height, unsigned edge);
// One black-coverage byte per pixel. The optional factor follows the JPEG IDCT.
std::vector<std::uint8_t> pdf_jbig2_mask(std::span<const std::uint8_t>, unsigned width, unsigned height, unsigned factor);
void decode_jls_plane(std::span<const std::uint8_t>,std::span<std::uint8_t>,unsigned,unsigned);
bool alternative_raster(std::span<const std::uint8_t>) noexcept;
// Signature and bounded header inspection. No raster allocation.
ExtraImageInfo extra_info(std::span<const std::uint8_t>);
Image decode_extra(std::span<const std::uint8_t>, unsigned edge = 0);
} // namespace cpv
