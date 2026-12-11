#pragma once
#include <array>
namespace cpv {
// Canonical edge patch: eight lines along the boundary, each ordered
// p3,p2,p1,p0,q0,q1,q2,q3. Two independent groups of four lines.
// beta and tc are unscaled 8-bit thresholds. Geometry/BS/QP selection
// and placement in the picture are the caller's responsibility.
using HevcDeblockPatch=std::array<int,64>;
struct HevcDeblockConfig {
    unsigned bit_depth{},component{},beta{};
    std::array<unsigned,2> tc{};
    std::array<bool,2> protect_p{},protect_q{};
};
HevcDeblockPatch hevc_deblock_edge(const HevcDeblockPatch& input,const HevcDeblockConfig& cfg);
} // namespace cpv
