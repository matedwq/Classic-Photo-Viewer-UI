#pragma once
#include "bmp.hpp"
namespace cpv {
enum class AvifKind { none,still,sequence };
AvifKind avif_kind(std::span<const std::uint8_t>);
class AvifPlayback {
    std::vector<Image> frames_;
    std::vector<unsigned> delays_;
    std::size_t current_{};
    std::uint64_t loops_{};
    std::uint64_t plays_{1};
    bool done_{};

  public:
    explicit AvifPlayback(std::span<const std::uint8_t>);
    const Image &image() const noexcept { return frames_[current_]; }
    auto index() const noexcept { return current_; }
    auto completed_plays() const noexcept { return loops_; }
    bool finished() const noexcept { return done_; }
    auto delay_ms() const noexcept { return delays_[current_]; }
    bool advance() noexcept;
};
} // namespace cpv
