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
    // Only complete, independent replacements have compact rows. A canvas
    // or streamed rectangle can depend on data from the previous frame.
    const AnimationRows* compact_rows() const noexcept{
        const auto& f=animation_.frames[index_];
        return !canvas_&&f.rows.matches(f.image)?&f.rows:nullptr;
    }
    void direct_rows() noexcept{direct_=true;}
    const Image& image() const{
        if(canvas_)return canvas_->image();
        if(direct_&&!expanded_.width)
            if(auto* rows=compact_rows())rows->expand(expanded_);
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
    mutable Image expanded_;
    bool direct_{};
    std::size_t index_{};
    std::uint64_t completed_{};
    bool finished_{};
};
}
