#pragma once
#include "av1_block_state.hpp"
#include "av1_first_tx_size.hpp"
namespace cpv {
struct Av1LeafPrefix {
    Av1PartitionLeaf geometry;
    Av1FirstBlock block;
    Av1IntraPrefix modes;
    Av1IntraTools tools;
    Av1PaletteMaps maps;
    Av1FirstTxSize tx;
};
// Keyframe tile prefix orchestration. Not a complete decoder.
// A real residual reader must consume ALL remaining leaf syntax before returning.
// Active IntraBC is explicitly unsupported here until displacement/candidate integration.
class Av1TilePrefixReader {
    struct Edge {
        unsigned end{},tx{},ny{},nu{};
        int mode{-1};
        std::array<std::uint16_t,8> y{},u{};
    };
    // Public palette routines accept unsigned spans; expand bounded edge records on demand.
    Av1RangeDecoder& d_;
    Av1Sequence s_;Av1FramePrefix f_;Av1FilterHeader h_;
    unsigned r0_,c0_,sb_,sr_{};
    Av1PartitionWalker walker_;
    Av1BlockState blocks_;
    Av1RestorationState restoration_;
    Av1IntraModeCdfs modes_;
    Av1IntraToolCdfs tools_;
    Av1PaletteMapCdfs maps_;
    Av1IntraTxCdfs tx_;
    std::vector<Edge> above_,left_;
public:
    using ResidualReader=std::function<void(Av1RangeDecoder&,const Av1LeafPrefix&)>;
    using RestorationVisitor=std::function<void(unsigned,unsigned,std::span<const Av1RestorationUnit>)>;
    Av1TilePrefixReader(Av1RangeDecoder&,const Av1Sequence&,const Av1FramePrefix&,const Av1Quantization&,const Av1FilterHeader&,unsigned r0,unsigned r1,unsigned c0,unsigned c1);
    Av1TilePrefixReader(const Av1TilePrefixReader&)=delete;
    Av1TilePrefixReader& operator=(const Av1TilePrefixReader&)=delete;
    // Exactly one SB, in raster order. False only at tile geometry completion.
    // Does not call range finish: caller must qualify tile termination separately.
    bool next(const ResidualReader&,const RestorationVisitor& = {});
    [[nodiscard]] const Av1PartitionStats& stats()const noexcept{return walker_.stats();}
};
}
