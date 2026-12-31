#pragma once
#include "bmp.hpp"
#include <algorithm>
namespace cpv {
// Resolve SOF height zero at a validated first-scan DNL boundary.
unsigned jpeg_scan_lines(std::span<const std::uint8_t> afterSof) noexcept;
// ITU T.81 example Huffman tables for abbreviated baseline streams.
std::span<const std::uint8_t> jpeg_standard_tables() noexcept;
// Native 8-bit Huffman JPEG: SOF0/SOF1 (8-bit samples) sequential single/multiple scans and SOF2 progressive scans.
// Grayscale, RGB/YCbCr, Adobe CMYK/YCCK and named non-Adobe CMYK.
// Returns top-down opaque BGRA; unsupported or malformed input throws.
// BLP1 stores independent B,G,R,A planes in a JPEG frame, without CMYK conversion.
Image decode_blp_jpeg(std::span<const std::uint8_t> bytes,unsigned width,unsigned height);
Image decode_jpeg(std::span<const std::uint8_t> bytes);
// The XT reconstruction must combine the residual before unassociation.
Image decode_jpeg_xt_base(std::span<const std::uint8_t> bytes);
// Single-component SOF1 DNG tiles. Keep codes at sensor precision.
std::vector<std::uint16_t> decode_jpeg_sensor(std::span<const std::uint8_t> bytes,unsigned width,unsigned height);
// JPEG XT sequential, full sampling. Planar unsigned codes before
// colour conversion, preserving the extra four bits of SOF1.
struct JpegResidual {
    unsigned precision{},channels{};
    std::vector<std::uint16_t> codes;
};
JpegResidual decode_jpeg_residual(std::span<const std::uint8_t>,unsigned width,unsigned height);
// Standalone JPEG readers can skip a bounded gap *between* header markers.
// Always stop on the first real marker: don't search past a second SOI,
// through segment payloads, or into entropy data. Strict codecs never call this.
struct JpegHeaderGaps {
    static constexpr std::size_t limit = 65536;
    std::size_t skipped{};
    bool align(std::span<const std::uint8_t> bytes, std::size_t& pos) noexcept {
        if (skipped>limit || pos>=bytes.size()) return false;
        const auto start=pos;
        auto p=start;
        while (p<bytes.size() && p-start<=limit-skipped) {
            if (bytes[p]!=0xff) {++p;continue;}
            const auto marker=p;
            while (p<bytes.size() && bytes[p]==0xff) ++p;
            if (p==bytes.size()) break;
            const unsigned code=bytes[p++];
            // Some writers leave stuffed zeroes or stray restart markers in
            // header padding. Restart markers within scans are checked separately.
            if (!code || (code>=0xd0 && code<=0xd7)) continue;
            if (marker!=start) {
                const bool segment=code==0xc0 || code==0xc1 || code==0xc2 || code==0xc4 ||
                    code==0xc9 || code==0xca || code==0xcc ||
                    code==0xda || code==0xdb || code==0xdd || (code>=0xe0 && code<=0xef) || code==0xfe;
                if (!segment || bytes.size()-p<2) return false;
                const unsigned length=unsigned(bytes[p])*256+bytes[p+1];
                if (length<2 || length>bytes.size()-p) return false;
                skipped+=marker-start;
                pos=marker;
            }
            return true;
        }
        return false;
    }
};
// The fixed Insta360 trailer also occurs in other containers. Check the
// surrounding JPEG structure independently before using any camera path.
inline bool has_insta360_trailer(std::span<const std::uint8_t> bytes) noexcept{
    static constexpr char magic[]="8db42d694ccc418790edff439fe026bf";
    constexpr std::size_t n=sizeof(magic)-1;
    return bytes.size()>=n&&std::equal(magic,magic+n,bytes.end()-n);
}
// Standalone viewing and shell thumbnails may show intact rows or a
// progressive image with a complete DC pass. Reduction uses the same
// denominators as decode_jpeg_reduced. Embedded streams remain strict.
struct JpegDisplay { Image image; bool partial{}; unsigned reduction=1; };
// BMP compressed payloads must match their outer geometry before allocation.
Image decode_bmp_jpeg(std::span<const std::uint8_t>,unsigned width,unsigned height);
JpegDisplay decode_jpeg_for_display(std::span<const std::uint8_t> bytes,unsigned denominator=1);
// The same entropy/parser and color path with an averaged reduced IDCT.
// denominator is exactly 1, 2, 4 or 8; dimensions round up. All encoded
// coefficients/scans are still validated. Progressive coefficient storage
// retains the ordinary shared 256 MiB budget. Scale 1 is decode_jpeg exactly.
// For ambiguous component IDs 0/1/2 only, DICOM can identify true RGB.
enum class JpegZeroBased { YCbCr, RGB };
Image decode_jpeg_reduced(std::span<const std::uint8_t> bytes,unsigned denominator,
                          JpegZeroBased layout=JpegZeroBased::YCbCr);
// JNG declares its raster, component count and precision before JDAT.
Image decode_jng_jpeg(std::span<const std::uint8_t> bytes,unsigned denominator,
                      unsigned width,unsigned height,unsigned channels,unsigned depth);
// TIFF baseline segment: explicit container color/sampling and independent global tables.
struct CmykIcc;
enum class TiffJpegMode { normal, interchange, rgba };
Image decode_jpeg_tiff(std::span<const std::uint8_t> bytes,std::span<const std::uint8_t> tables,
                       unsigned width,unsigned height,unsigned photo,unsigned hsub,unsigned vsub,bool studio=false,const CmykIcc* ink=nullptr,unsigned depth=8,
                       TiffJpegMode mode=TiffJpegMode::normal);
}
