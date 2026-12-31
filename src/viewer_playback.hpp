#pragma once
#include "scene.hpp"
#include "svg.hpp"
#include "jxl.hpp"
#include "heif_playback.hpp"
#include "avif_playback.hpp"
#include "apng_playback.hpp"
#include "gif_playback.hpp"
#include "webp_playback.hpp"
#include <variant>
#include <chrono>

namespace cpv {
// Anchor the next deadline to presentation time, not decode completion.
// Absorb normal jitter. Rebase after a missed interval rather than flashing
// through the backlog, keeping the newly displayed frame for its duration.
template<class Clock,class D,class N>
auto frame_deadline(std::chrono::time_point<Clock,D> previous,
                    std::chrono::time_point<Clock,N> now,std::chrono::nanoseconds duration){
    auto target=previous+duration;
    if(target>now)return target;
    if(now-target>=duration)return now+duration;
    return decltype(target){now};
}
// Reserve at most 32 MiB of queued BGRA surfaces, including in-flight
// preparation. Keep slow timelines close to the displayed frame.
constexpr unsigned lookahead_frames(unsigned w,unsigned h,std::uint64_t delayNS) noexcept{
    const auto pixels=std::uint64_t(w)*h;
    if(!pixels||delayNS>500000000)return 0;
    const auto slots=(8u*1024*1024)/pixels;
    const unsigned target=delayNS<=50000000?3:delayNS<=100000000?2:1;
    return slots<target?unsigned(slots):target;
}
class ViewerPlayback {
    std::variant<cpv::ApngPlayback,cpv::GifPlayback,cpv::WebpPlayback,cpv::JxlPlayback,cpv::AvifPlayback,cpv::HeifPlayback,cpv::SvgPlayback,cpv::ScenePlayback> model_;
public:
    explicit ViewerPlayback(cpv::ScenePlayback&& a):model_(std::move(a)){}
    explicit ViewerPlayback(cpv::SvgPlayback&& a):model_(std::move(a)){}
    explicit ViewerPlayback(cpv::HeifPlayback&& a):model_(std::move(a)){}
    explicit ViewerPlayback(cpv::AvifPlayback&& a):model_(std::move(a)){}
    explicit ViewerPlayback(cpv::JxlPlayback&& j):model_(std::move(j)){}
    explicit ViewerPlayback(cpv::Apng a):model_(std::in_place_type<cpv::ApngPlayback>,std::move(a)){}
    explicit ViewerPlayback(cpv::PreparedGif&& g):model_(std::in_place_type<cpv::GifPlayback>,std::move(g)){}
    explicit ViewerPlayback(cpv::Gif g):model_(std::in_place_type<cpv::GifPlayback>,std::move(g)){}
    explicit ViewerPlayback(cpv::WebpAnimation a):model_(std::in_place_type<cpv::WebpPlayback>,std::move(a)){}
    const cpv::GifPlayback* gif() const noexcept{return std::get_if<cpv::GifPlayback>(&model_);}
    bool unchanged() const noexcept{
        if(auto* p=std::get_if<SvgPlayback>(&model_))return p->unchanged();
        if(auto* p=std::get_if<ScenePlayback>(&model_))return p->unchanged();
        return false;
    }
    bool immutable_frame() const noexcept{
        if(auto* p=std::get_if<ApngPlayback>(&model_))return p->immutable_frame();
        if(auto* p=std::get_if<WebpPlayback>(&model_))return p->immutable_frame();
        if(auto* p=gif())return p->retained_opaque();
        return false;
    }
    // Opt in only on the serial Mac presentation worker. Other consumers
    // continue to expand the straight BGRA raster during advance().
    const AnimationRows* direct_rows() noexcept{
        if(auto* p=std::get_if<ApngPlayback>(&model_)){p->direct_rows();return p->compact_rows();}
        if(auto* p=std::get_if<WebpPlayback>(&model_)){p->direct_rows();return p->compact_rows();}
        return nullptr;
    }
    const cpv::Image& image() const{return std::visit([](const auto& p)->const cpv::Image&{return p.image();},model_);}
    std::size_t index() const noexcept{return std::visit([](const auto& p){return p.index();},model_);}
    std::uint64_t completed_plays() const noexcept{return std::visit([](const auto& p){return p.completed_plays();},model_);}
    bool finished() const noexcept{return std::visit([](const auto& p){return p.finished();},model_);}
    std::uint32_t delay_ms() const noexcept{return std::visit([](const auto& p){return p.delay_ms();},model_);}
    // Preserve sub-millisecond durations until the platform timer is armed.
    std::uint64_t presentation_ns() const noexcept {
        if(const auto* apng=std::get_if<ApngPlayback>(&model_))return apng->presentation_ns();
        if(const auto* webp=std::get_if<WebpPlayback>(&model_))return webp->presentation_ns();
        if(const auto* scene=std::get_if<ScenePlayback>(&model_))return scene->presentation_ns();
        const auto ms=delay_ms();
        return std::uint64_t(ms<10?10:ms)*1000000;
    }
    bool advance(){return std::visit([](auto& p){return p.advance();},model_);}
};
}
