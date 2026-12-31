#pragma once
#include "bmp.hpp"
#include <array>
#include <optional>
#include <memory>
#include <utility>
namespace cpv {
enum class GifDispose : std::uint8_t {unspecified=0,keep=1,background=2,previous=3};
struct GifStream;
struct GifFrame {
    Image image; // Rectangle dimensions, with straight BGRA8 pixels for small animations.
    // Large animations retain indexed rectangles instead of expanding every pixel.
    std::vector<std::uint8_t> indices;
    std::vector<std::array<std::uint8_t,4>> palette;
    std::uint32_t x{},y{};
    std::uint16_t delay_cs{};
    GifDispose dispose{};
    bool user_input{};
    std::optional<std::uint8_t> transparent_index;
    std::shared_ptr<const GifStream> stream{}; // Only the viewer defers large tails.
};
struct Gif {
    std::uint32_t width{},height{};
    std::optional<std::array<std::uint8_t,4>> background;
    // Raw NETSCAPE/ANIMEXTS loop field: absent, zero, and nonzero distinct.
    // Nonzero counts denote additional repeats after the initial play.
    std::optional<std::uint16_t> loop_count;
    std::vector<GifFrame> frames;
};
std::vector<std::uint8_t> decode_gif_lzw(std::span<const std::uint8_t> bytes,unsigned minimum_code_size,std::size_t expected);
// The decoder is the only producer. Keep rectangles read-only until the
// player takes ownership so its palette and alpha checks remain valid.
class PreparedGif {
    friend class GifPlayback;
    friend PreparedGif prepare_gif_viewer(std::span<const std::uint8_t>,bool&);
    Gif movie_;
    bool verified_;
    PreparedGif(Gif&& movie,bool verified):movie_(std::move(movie)),verified_(verified){}
public:
    PreparedGif(const PreparedGif&)=delete;
    PreparedGif(PreparedGif&&) noexcept=default;
    std::span<const GifFrame> frames() const & noexcept{return movie_.frames;}
};
PreparedGif prepare_gif_viewer(std::span<const std::uint8_t> bytes,bool& partial);
GifFrame expand_gif_rectangle(const GifFrame& frame);
Gif decode_gif_for_display(std::span<const std::uint8_t> bytes,bool& partial);
Image recover_gif_frame(std::span<const std::uint8_t> bytes,std::uint64_t pixels,unsigned axis,unsigned blocks,unsigned frames);
// The caller has already validated the entire container, including the trailer.
// This prefix must end immediately after the first image data terminator.
Gif decode_gif_poster_prefix(std::span<const std::uint8_t> bytes,bool indexed);
Gif decode_gif(std::span<const std::uint8_t> bytes);
}
