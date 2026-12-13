#pragma once
#include "av1_intra_tools.hpp"
namespace cpv {
struct Av1PaletteMap {
    unsigned width{},height{},visible_width{},visible_height{};
    std::vector<unsigned> indices;
};
struct Av1PaletteMaps { bool deferred_intrabc{}; Av1PaletteMap y,uv; };
// First leaf of each tile, default palette index CDFs, adaptive within each map.
// Stops at read_block_tx_size; no IntraBC vector or transform syntax consumed.
Av1PaletteMaps read_av1_palette_maps(Av1RangeDecoder&,const Av1Sequence&,const Av1FramePrefix&,const Av1FirstBlock&,const Av1IntraTools&,unsigned mi_row,unsigned mi_col);
}
