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

namespace cpv {
class ViewerPlayback {
    std::variant<cpv::ApngPlayback,cpv::GifPlayback,cpv::WebpPlayback,cpv::JxlPlayback,cpv::AvifPlayback,cpv::HeifPlayback,cpv::SvgPlayback,cpv::ScenePlayback> model_;
public:
    explicit ViewerPlayback(cpv::ScenePlayback&& a):model_(std::move(a)){}
    explicit ViewerPlayback(cpv::SvgPlayback&& a):model_(std::move(a)){}
    explicit ViewerPlayback(cpv::HeifPlayback&& a):model_(std::move(a)){}
    explicit ViewerPlayback(cpv::AvifPlayback&& a):model_(std::move(a)){}
    explicit ViewerPlayback(cpv::JxlPlayback&& j):model_(std::move(j)){}
    explicit ViewerPlayback(cpv::Apng a):model_(std::in_place_type<cpv::ApngPlayback>,std::move(a)){}
    explicit ViewerPlayback(cpv::Gif g):model_(std::in_place_type<cpv::GifPlayback>,std::move(g)){}
    explicit ViewerPlayback(cpv::WebpAnimation a):model_(std::in_place_type<cpv::WebpPlayback>,std::move(a)){}
    const cpv::Image& image() const noexcept{return std::visit([](const auto& p)->const cpv::Image&{return p.image();},model_);}
    std::size_t index() const noexcept{return std::visit([](const auto& p){return p.index();},model_);}
    std::uint64_t completed_plays() const noexcept{return std::visit([](const auto& p){return p.completed_plays();},model_);}
    bool finished() const noexcept{return std::visit([](const auto& p){return p.finished();},model_);}
    std::uint32_t delay_ms() const noexcept{return std::visit([](const auto& p){return p.delay_ms();},model_);}
    // Retain fractional APNG durations until the OS timer is armed.
    std::uint64_t presentation_ns() const noexcept {
        if(const auto* apng=std::get_if<ApngPlayback>(&model_))return apng->presentation_ns();
        const auto ms=delay_ms();
        return std::uint64_t(ms<10?10:ms)*1000000;
    }
    bool advance(){return std::visit([](auto& p){return p.advance();},model_);}
};
}
