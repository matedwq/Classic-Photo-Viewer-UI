#pragma once
#include "av1_palette_map.hpp"
#include "av1_filter_header.hpp"
namespace cpv {
struct Av1FirstTxSize {
    bool deferred_intrabc{};
    unsigned size{},width{},height{},depth{},coded_depth{};
};
// First tile leaf only, no above/left neighbors. IntraBC stops without reading.
Av1FirstTxSize read_av1_first_tx_size(Av1RangeDecoder&,const Av1FirstBlock&,const Av1FilterHeader&,const Av1PaletteMaps&);
}
