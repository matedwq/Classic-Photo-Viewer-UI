#pragma once
#include "extra_formats.hpp"
#include <functional>
#include <memory>
#include <string>

namespace cpv {
using SceneBytes = std::span<const std::uint8_t>;
bool scene_signature(SceneBytes) noexcept;
struct SvgPage;
struct TiffInput;
struct Scene {
    Image poster(unsigned edge) const;
    ExtraImageInfo info{};
    unsigned frames = 1, plays = 0;
    std::function<Image(unsigned, unsigned)> draw;
    std::function<unsigned(unsigned)> delay;
    bool preview=false;
    unsigned pages=1;
    unsigned textureLevels=0;
    std::function<Image(unsigned,unsigned,std::shared_ptr<SvgPage>*)> prepare;
    bool savedComposite=false;
    enum class Projection { layers, merged, thumbnail };
    std::shared_ptr<Projection> projection;
    double framesPerSecond{};
    std::vector<std::uint64_t> durationNS;
    std::shared_ptr<bool> svgActive;
    // Sequential playback may keep an unchanged surface. Random-access
    // drawing and thumbnail extraction remain independent.
    // A false result guarantees the previous pixels remain valid.
    std::function<bool(unsigned, Image&)> present;
};
// Raster frames borrow the caller’s immutable input until the scene is discarded.
Scene parse_scene(SceneBytes);
bool collection_signature(SceneBytes) noexcept;
Scene parse_collection(SceneBytes);
class ScenePlayback {
    std::vector<std::uint8_t> source_;
    Scene scene_;
    std::shared_ptr<SvgPage> prepared_;
    Image image_;
    std::vector<std::shared_ptr<const Image>> loop_;
    bool unchanged_{};
    void remember_sample();
    unsigned index_{};
    std::uint64_t loops_{};
    bool done_{};
    void open_first_page();
    ScenePlayback()=default;

  public:
    // Keep the random-access file alive as long as its indexed pages.
    static std::unique_ptr<ScenePlayback> microscopy(TiffInput,std::shared_ptr<void> owner);
    static std::unique_ptr<ScenePlayback> photo_views(std::vector<std::uint8_t>&,
        const Image&,std::string_view suffix,std::string_view& description);
    explicit ScenePlayback(SceneBytes);
    explicit ScenePlayback(std::vector<std::uint8_t>&&);
    unsigned pages() const noexcept { return scene_.pages; }
    Image page(unsigned i,std::shared_ptr<SvgPage>* prepared=nullptr) const;
    std::shared_ptr<SvgPage> take_page() {return std::move(prepared_);}
    unsigned levels() const noexcept {return scene_.textureLevels;}
    bool scan()const noexcept{return scene_.info.format=="DjVu";}
    ScenePlayback(const ScenePlayback&)=delete;
    ScenePlayback& operator=(const ScenePlayback&)=delete;
    ScenePlayback(ScenePlayback&&) noexcept=default;
    ScenePlayback& operator=(ScenePlayback&&) noexcept=default;
    bool saved_composite() const noexcept {return scene_.savedComposite||
        (scene_.projection&&*scene_.projection==Scene::Projection::merged);}
    bool preview() const noexcept { return scene_.projection?
        *scene_.projection==Scene::Projection::thumbnail:scene_.preview; }
    Image take_still() { return std::move(image_); }
    bool unchanged() const noexcept {return unchanged_;}
    const Image &image() const noexcept {
        return loops_&&!loop_.empty()?*loop_[index_]:image_;
    }
    std::size_t index() const noexcept { return index_; }
    std::uint64_t completed_plays() const noexcept { return loops_; }
    bool finished() const noexcept { return done_; }
    std::uint32_t delay_ms() const { return scene_.delay ? scene_.delay(index_) : 0; }
    std::uint64_t presentation_ns() const;
    bool advance();
};
namespace layers { struct Archive; }
namespace scene {
using B = SceneBytes;
using V = std::vector<std::uint8_t>;
using S = std::string_view;
void require(bool);
B slice(B, std::size_t, std::size_t);
unsigned le(B, std::size_t, unsigned n = 4);
unsigned crc(B);
Scene lottie(B, S);
bool svga_signature(B) noexcept;
Scene svga_movie(B,layers::Archive* = nullptr);
Scene vector_page(S kind,unsigned w,unsigned h,std::string xml);
Scene vector_page(S kind,unsigned w,unsigned h,std::shared_ptr<SvgPage> page);
Scene metafile(B, bool);
} // namespace scene
} // namespace cpv
