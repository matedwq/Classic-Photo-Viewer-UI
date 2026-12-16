#pragma once
#include "apng_canvas.hpp"
namespace cpv {
// Presentation order and timing policy, independent of the OS timer.
// Finite playback stops on its final displayed frame.
class ApngPlayback {
public:
    explicit ApngPlayback(Apng animation);
    const Image& image() const noexcept{return canvas_.image();}
    std::size_t index() const noexcept{return index_;}
    std::uint64_t completed_plays() const noexcept{return completed_;}
    bool finished() const noexcept{return finished_;}
    std::uint32_t delay_ms() const noexcept;
    bool advance();
private:
    Apng animation_;
    ApngCanvas canvas_;
    std::size_t index_{};
    std::uint64_t completed_{};
    bool finished_{};
};
}
