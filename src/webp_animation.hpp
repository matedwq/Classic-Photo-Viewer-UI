#pragma once
#include "animation_rows.hpp"
#include "webp_alpha.hpp"
#include <memory>
namespace cpv {
struct WebpAnimationFrame {
    Image image; // straight BGRA rectangle, not composited
    std::uint32_t x{},y{},duration_ms{};
    bool dispose_background{},no_blend{};
    WebpCodec codec{};
    bool alpha_hint{}; // bitstream feature used for independent full-frame optimization
    AnimationRows rows{}; // Only prepare_*_viewer may compact full replacements.
};
struct WebpAnimation {
    std::uint32_t width{},height{};
    std::array<std::uint8_t,4> background_bgra{};
    std::uint16_t loop_count{}; // total plays; zero infinite
    std::vector<WebpAnimationFrame> frames;
    // Only populated for streaming playback. Ranges index this owned input.
    std::shared_ptr<const std::vector<std::uint8_t>> source{};
    std::vector<WebpFrame> ranges{};
    bool partial{};
};
// Oversized timelines keep compressed data and decode one rectangle per tick.
WebpAnimation prepare_webp_playback(std::span<const std::uint8_t> bytes);
WebpAnimation prepare_webp_playback(std::vector<std::uint8_t>&& bytes);
// Decode all rectangles with a 128 MiB retained raster budget.
// Raw timing is preserved; presentation policy and canvas are separate.
WebpAnimation decode_webp_animation(std::span<const std::uint8_t> bytes);
WebpAnimation prepare_webp_viewer(std::vector<std::uint8_t>&& bytes);
}
