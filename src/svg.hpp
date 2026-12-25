#pragma once
#include "extra_formats.hpp"
#include <utility>
#include <map>
#include <memory>
#include <stop_token>
#include <string>
namespace cpv {
bool has_svg_signature(std::span<const std::uint8_t>) noexcept;
// Per-player cache of embedded raster layers, with document-local numeric IDs.
// Standalone SVG cannot access this table.
struct SvgAssets {
    std::map<unsigned, std::string> encoded;
    std::map<unsigned, Image> decoded;
    std::size_t bytes{};
    bool document{};
    bool lottie{};
    struct Outline {std::string commands; double extent;};
    std::vector<Outline> outlines;
    struct Cache;
    std::shared_ptr<Cache> geometry;
    // Exclusive upper bound for the last rendered timeline sample.
    double unchangedUntil{};
};
// Coordinates are in the scaled page, before rotation. Only the requested
// rectangle owns a pixel buffer, regardless of the virtual page dimensions.
struct SvgViewport {
    unsigned pageWidth, pageHeight, x, y, width, height;
    std::stop_token stop{};
};
struct SvgPage {
    std::string markup;
    SvgAssets assets;
    Image draw(unsigned edge=0,const SvgViewport* region=nullptr);
};
// Standalone SVG. No scripts, external documents, fonts or system renderer.
ExtraImageInfo read_svg(std::span<const std::uint8_t>, Image *output, unsigned edge,
                        std::uint64_t elapsed=0,bool* animated=nullptr,SvgAssets* assets=nullptr,const SvgViewport* region=nullptr);
class SvgPlayback {
    std::vector<std::uint8_t> bytes_;
    Image image_;
    std::uint64_t index_{};
    SvgAssets assets_;
    bool active_=true;
public:
    SvgPlayback(std::span<const std::uint8_t> bytes,Image&& first):bytes_(bytes.begin(),bytes.end()),image_(std::move(first)){}
    const Image& image()const noexcept{return image_;}
    std::size_t index()const noexcept{return index_;}
    std::uint64_t completed_plays()const noexcept{return 0;}
    bool finished()const noexcept{return !active_;}
    std::uint32_t delay_ms()const noexcept{return 40;}
    bool advance();
};
} // namespace cpv
