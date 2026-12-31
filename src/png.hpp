#pragma once
#include "bmp.hpp"
#include <functional>
#include <memory>
namespace cpv {
// IEEE CRC shared by PNG, APNG and local scene containers.
std::uint32_t image_crc32(std::span<const std::uint8_t> data) noexcept;
// All legal static PNG color types/depths, including Adam7, straight BGRA8 output.
// 16-bit samples are rounded to 8-bit; transparency compared at source depth.
bool has_png_signature(std::span<const std::uint8_t> bytes) noexcept;
// Offset added to IHDR fields for an Apple CgBI header, zero otherwise.
unsigned png_header_shift(std::span<const std::uint8_t> bytes);
// For an invalid height only accept a correction authenticated by the IHDR CRC.
unsigned png_display_height(std::span<const std::uint8_t> bytes);
// Recovered images contain complete rows, or complete Adam7 scanlines.
struct PngDisplay{Image image;bool partial;bool embedded=false;bool knownOpaque=false;};
struct PhotoDetail;
PngDisplay open_png_view(std::vector<std::uint8_t>& input,std::shared_ptr<const PhotoDetail>& detail);
PngDisplay decode_png_for_display(std::span<const std::uint8_t> bytes);
// APNG validates the source chunks and supplies the concatenated frame
// stream separately. The small PNG envelope contains a single empty IDAT.
using PngRow=std::function<void(std::span<const std::uint8_t>)>;
Image decode_png_frame(std::span<const std::uint8_t> envelope,std::span<const std::uint8_t> stream,const PngRow* rows=nullptr,bool* sameRow=nullptr,std::vector<std::uint8_t>* workspace=nullptr);
// Decode only the independently encoded APNG poster, without later frames.
Image decode_apng_default(std::span<const std::uint8_t> bytes,const PngRow* sink=nullptr,bool* sameRow=nullptr);
// Strict non-interlaced BGRA scanlines. The consumer must discard all
// rows on failure, including a final checksum error.
void png_rows(std::span<const std::uint8_t> bytes,const PngRow& consume);
// Deliver unfiltered RGB/RGBA directly when no colour or transparency
// conversion is required. Otherwise use the ordinary BGRA consumer.
using PngNativeRow=std::function<void(std::span<const std::uint8_t>,unsigned)>;
void png_thumbnail_rows(std::span<const std::uint8_t>,const PngNativeRow&);
// Large non-interlaced PNGs are reduced as complete rows arrive.
Image decode_png_reduced(std::span<const std::uint8_t> bytes,unsigned edge);
Image decode_png(std::span<const std::uint8_t> bytes);
}
