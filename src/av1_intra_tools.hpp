#pragma once
#include "av1_intra_prefix.hpp"
namespace cpv {
struct Av1IntraTools {
    bool deferred_intrabc{};
    std::vector<unsigned> y,u,v;
    int filter_mode{-1};
};
// First leaf only: no above/left palette cache. Stops before palette indices.
Av1IntraTools read_av1_intra_tools(Av1RangeDecoder&,const Av1Sequence&,const Av1FramePrefix&,const Av1FirstBlock&,const Av1IntraPrefix&);
}
