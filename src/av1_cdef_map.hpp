#pragma once
#include "av1_tile_prefix.hpp"
#include "av1_cdef.hpp"
namespace cpv {
// One active 8x8 luma area, including partial picture-edge blocks.
// Primary/secondary strengths and damping already scaled for depth.
// Chroma uses damping-1, variance adjusts luma primary only.
struct Av1CdefBlock {
    unsigned x{},y{},index{},y_primary{},y_secondary{},uv_primary{},uv_secondary{},damping{};
};
unsigned av1_cdef_adjust_primary(unsigned strength,unsigned variance);
unsigned av1_cdef_chroma_direction(unsigned direction,unsigned sx,unsigned sy);
// Collect each decoded leaf once (not each transform). Validate all MI
// coverage even when filtering is disabled. Finish emits active blocks only.
class Av1CdefMap {
    struct Cell {unsigned covered{},non_skip{};int index{-1};};
    Av1Sequence s_;Av1FramePrefix f_;Av1FilterHeader h_;
    unsigned cols_{},rows_{};
    bool enabled_{},finished_{};
    std::vector<Cell> cells_;
public:
    Av1CdefMap(const Av1Sequence&,const Av1FramePrefix&,const Av1Quantization&,const Av1FilterHeader&);
    void add(const Av1LeafPrefix&);
    std::vector<Av1CdefBlock> finish();
};
}
