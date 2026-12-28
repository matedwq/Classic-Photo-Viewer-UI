#pragma once
#include "apng_canvas.hpp"
#include <optional>
namespace cpv {
// Presentation order and timing policy, independent of the OS timer.
// Finite playback stops on its final displayed frame.
class ApngPlayback {
public:
    explicit ApngPlayback(Apng animation);
    // Only full retained replacements survive an advance unchanged.
    bool immutable_frame() const noexcept{return !canvas_&&!animation_.frames[index_].image.pixels.empty();}
    const Image& image() const noexcept{
        if(canvas_)return canvas_->image();
        const auto& frame=animation_.frames[index_].image;
        return frame.pixels.empty()?expanded_:frame;
    }
    std::size_t index() const noexcept{return index_;}
    std::uint64_t completed_plays() const noexcept{return completed_;}
    bool finished() const noexcept{return finished_;}
    std::uint32_t delay_ms() const noexcept;
    std::uint64_t presentation_ns() const noexcept {
        const auto& f=animation_.frames[index_];
        const auto den=f.delay_den?f.delay_den:100u;
        const auto ns=(1000000000ull*f.delay_num+den/2)/den;
        // Keep zero-delay recovery while honouring high-rate APNGs.
        return ns==0?10000000ull:ns<4166667ull?4166667ull:ns;
    }
    bool advance();
private:
    void show(std::size_t index);
    Apng animation_;
    std::optional<ApngCanvas> canvas_;
    Image expanded_;
    std::size_t index_{};
    std::uint64_t completed_{};
    bool finished_{};
};
}
