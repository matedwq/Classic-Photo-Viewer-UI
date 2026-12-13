#pragma once
#include "av1_first_block.hpp"
namespace cpv {
struct Av1IntraPrefix {
    unsigned use_intrabc{},has_chroma{},cfl_allowed{};
    int y_mode{-1},uv_mode{-1},angle_y{},angle_uv{},alpha_u{},alpha_v{};
};
// First leaf of an independently displayed keyframe tile only (no neighbors).
// A signaled IntraBC is reported without consuming its motion vector.
// Stops before palette and filter-intra syntax, not pixel prediction.
Av1IntraPrefix read_av1_intra_prefix(Av1RangeDecoder&,const Av1Sequence&,const Av1FramePrefix&,
    const Av1FirstBlock&,unsigned mi_row,unsigned mi_col);
}
