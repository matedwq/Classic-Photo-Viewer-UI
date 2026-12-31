#pragma once
#include "gif.hpp"
#include <memory>
namespace cpv {
class GifCanvas {
public:
    explicit GifCanvas(const Gif& gif);
    const Image& image() const noexcept{return canvas_;}
    const Image& show(const GifFrame& frame);
    void reset() noexcept;
    // Nonzero source alpha is always 255 after validation. Hidden RGB
    // can only enter the canvas through its logical background.
    bool premultiplied()const noexcept{return initial_==Pixel{}||initial_[3]==255;}
private:
    using Pixel=std::array<std::uint8_t,4>;
    friend class GifPlayback;
    const Image& draw(const GifFrame&,bool verified);
    Image canvas_;
    Pixel initial_{},background_{},clear_{};
    std::uint32_t x_{},y_{},w_{},h_{};
    GifDispose pending_=GifDispose::unspecified;
    std::vector<std::uint8_t> previous_;
    bool blank_after_disposal_{};
    void clear_outside(const GifFrame&) noexcept;
    void dispose() noexcept;
};
class GifPlayback {
public:
    explicit GifPlayback(Gif gif);
    explicit GifPlayback(PreparedGif&& gif);
    const Image& image() const noexcept{
        if(canvas_)return canvas_->image();
        const auto& f=gif_.frames[index_];
        return f.indices.empty()?f.image:*expanded_;
    }
    std::shared_ptr<const Image> indexed_surface() const noexcept{
        return !canvas_&&!gif_.frames[index_].indices.empty()?expanded_:nullptr;
    }
    bool premultiplied_canvas() const noexcept{return canvas_&&canvas_->premultiplied();}
    bool opaque_sequence() const noexcept{return !canvas_;}
    bool retained_opaque() const noexcept{return !canvas_&&gif_.frames[index_].indices.empty();}
    std::size_t index() const noexcept{return index_;}
    std::uint64_t completed_plays() const noexcept{return completed_;}
    bool finished() const noexcept{return finished_;}
    std::uint32_t delay_ms() const noexcept;
    bool advance();
private:
    GifPlayback(Gif&&,bool verified);
    Gif gif_;
    bool verified_{};
    std::optional<GifCanvas> canvas_;
    std::shared_ptr<Image> expanded_;
    std::size_t source_=~std::size_t{};
#ifdef __APPLE__
    static constexpr std::size_t reuseLimit=16u*1024u*1024u;
    std::shared_ptr<Image> spare_;
    std::size_t spareSource_=~std::size_t{};
    std::vector<std::shared_ptr<Image>> repeated_;
#endif
    void present(std::size_t index);
    std::size_t index_{};
    std::uint64_t completed_{};
    bool finished_{};
};
}
