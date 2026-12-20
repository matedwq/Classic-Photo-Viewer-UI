#pragma once
#include "extra_formats.hpp"
#include <utility>
#include <map>
#include <string>
namespace cpv {
bool has_svg_signature(std::span<const std::uint8_t>) noexcept;
// Per-player cache of embedded raster layers, with document-local numeric IDs.
// Standalone SVG cannot access this table.
struct SvgAssets {
    std::map<unsigned, std::string> encoded;
    std::map<unsigned, Image> decoded;
    std::size_t bytes{};
};
// Standalone SVG. No scripts, external documents, fonts or system renderer.
ExtraImageInfo read_svg(std::span<const std::uint8_t>, Image *output, unsigned edge,
                        std::uint64_t elapsed=0,bool* animated=nullptr,SvgAssets* assets=nullptr);
class SvgPlayback {
    std::vector<std::uint8_t> bytes_;
    Image image_;
    std::uint64_t index_{};
public:
    SvgPlayback(std::span<const std::uint8_t> bytes,Image&& first):bytes_(bytes.begin(),bytes.end()),image_(std::move(first)){}
    const Image& image()const noexcept{return image_;}
    std::size_t index()const noexcept{return index_;}
    std::uint64_t completed_plays()const noexcept{return 0;}
    bool finished()const noexcept{return false;}
    std::uint32_t delay_ms()const noexcept{return 40;}
    bool advance();
};
} // namespace cpv
