#pragma once
#include "webp_canvas.hpp"
#include <future>
#include <optional>
namespace cpv {
// OS-independent presentation state. Raw ANMF timing is retained in frames.
// Nonzero loop_count means total plays; zero means infinite.
class WebpPlayback {
public:
    explicit WebpPlayback(WebpAnimation animation);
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
    std::uint64_t presentation_ns() const noexcept{
        const auto ms=animation_.frames[index_].duration_ms;
        return ms==0?10000000ull:ms<5?4166667ull:ms*1000000ull;
    }
    bool advance();
private:
    void show(std::size_t index);
    WebpAnimation animation_;
    std::optional<WebpCanvas> canvas_;
    std::future<Image> upcoming_;
    Image expanded_;
    std::size_t index_{};
    std::uint64_t completed_{};
    bool finished_{};
};
}
