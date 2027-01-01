#pragma once
#include <cstdint>
#include <span>
namespace cpv {
// Header inspection only. No reconstructed pixels or embedded preview.
struct VvcStill {
    unsigned width{},height{},depth{},chroma{},profile{},level{},slices{};
};
VvcStill inspect_vvc_still(std::span<const std::uint8_t> bytes);
}
