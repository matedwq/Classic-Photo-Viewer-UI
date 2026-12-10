#pragma once
#include "webp_container.hpp"
namespace cpv {
// RFC 6386 boolean arithmetic decoder, bounded to one partition.
class Vp8Bool {
    std::span<const std::uint8_t> bytes_;
    std::size_t bit_{8};
    unsigned range_{255},value_{};
public:
    explicit Vp8Bool(std::span<const std::uint8_t> bytes);
    bool read(unsigned probability=128);
    unsigned literal(unsigned bits);
    int signed_literal(unsigned bits);
};
struct Vp8Header {
    unsigned width{},height{},version{},horizontal_scale{},vertical_scale{};
    bool color_space{},clamping{},segmented{},update_map{},update_features{},absolute{};
    std::array<int,4> segment_quant{},segment_filter{};
    std::array<unsigned,3> segment_prob{255,255,255};
    bool simple_filter{},filter_deltas{},update_filter_deltas{};
    unsigned filter_level{},sharpness{},quantizer{};
    std::array<int,4> ref_delta{},mode_delta{};
    std::array<int,5> quant_delta{};
    bool refresh_entropy{};
    WebpRange control;
    std::vector<WebpRange> coefficients;
};
// Read only key-frame control prefix through refresh_entropy and partition bounds.
// Probability updates, macroblock syntax, coefficients and pixels are deferred.
Vp8Header read_vp8_header(std::span<const std::uint8_t> payload);
}
