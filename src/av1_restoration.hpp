#pragma once
#include "av1_filter_header.hpp"
#include "av1_range.hpp"
namespace cpv {
struct Av1RestorationUnit {
    unsigned plane{},row{},col{},type{},sgr_set{}; // type: 0 none, 1 Wiener, 2 SGR
    std::array<int,6> wiener{};
    std::array<int,2> sgr{};
};
class Av1RestorationState {
    std::array<std::uint16_t,3> wiener_{11570,32768,0},sgr_{16855,32768,0};
    std::array<std::uint16_t,4> switchable_{9413,22581,32768,0};
    std::array<std::array<int,6>,3> ref_wiener_{};
    std::array<std::array<int,2>,3> ref_sgr_{};
public:
    Av1RestorationState();
    Av1RestorationUnit read_unit(Av1RangeDecoder&,unsigned wire_type,unsigned plane,unsigned row,unsigned col);
    std::array<unsigned,3> counts()const noexcept{return {wiener_.back(),sgr_.back(),switchable_.back()};}
};
// Invoke before partition for each superblock, retaining state for the tile.
std::vector<Av1RestorationUnit> read_av1_restoration(Av1RangeDecoder&,Av1RestorationState&,const Av1Sequence&,const Av1FramePrefix&,const Av1FilterHeader&,unsigned mi_row,unsigned mi_col);
}
