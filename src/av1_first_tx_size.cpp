#include "av1_first_tx_size.hpp"
#include <array>
namespace cpv {
namespace {
struct Block { unsigned w,h,max_tx,max_depth; };
constexpr Block blocks[]={{1,1,0,0},{1,2,5,1},{2,1,6,1},{2,2,1,1},{2,4,7,2},{4,2,8,2},{4,4,2,2},{4,8,9,3},{8,4,10,3},{8,8,3,3},{8,16,11,4},{16,8,12,4},{16,16,4,4},{16,32,4,4},{32,16,4,4},{32,32,4,4},{1,4,13,2},{4,1,14,2},{2,8,15,3},{8,2,16,3},{4,16,17,4},{16,4,18,4}};
constexpr unsigned split[]={0,0,1,2,3,0,0,1,1,2,2,3,3,5,6,7,8,9,10};
constexpr unsigned widths[]={4,8,16,32,64,4,8,8,16,16,32,32,64,4,16,8,32,16,64};
constexpr unsigned heights[]={4,8,16,32,64,8,4,16,8,32,16,64,32,16,4,32,8,64,16};
}
Av1FirstTxSize read_av1_first_tx_size(Av1RangeDecoder& d,const Av1FirstBlock& b,const Av1FilterHeader& f,const Av1PaletteMaps& maps){
    const Block* block=nullptr;
    for(const auto& v:blocks)if(v.w==b.mi_width&&v.h==b.mi_height){block=&v;break;}
    if(!block||f.tx_mode>2||b.lossless>1||b.skip>1)throw std::runtime_error("AV1 first transform context");
    if(maps.deferred_intrabc)return {true,0,0,0,0,0};
    if(b.lossless)return {false,0,4,4,0,0};
    if(!f.tx_mode)throw std::runtime_error("AV1 nonlossless ONLY_4X4 context");
    unsigned tx=block->max_tx,depth=0,coded=0;
    if(block->max_depth&&f.tx_mode==2){
        // Context zero: neither upper nor left block exists at the tile origin.
        if(block->max_depth==1){std::array<std::uint16_t,3> c{19968,32768,0};depth=d.symbol(c);}
        else {
            constexpr std::uint16_t rows[][2]={{12272,30172},{12986,15180},{5782,11475}};
            const auto& row=rows[block->max_depth-2];
            std::array<std::uint16_t,4> c{row[0],row[1],32768,0};depth=d.symbol(c);
        }
        coded=1;
        for(unsigned i=0;i<depth;++i)tx=split[tx];
    }
    return {false,tx,widths[tx],heights[tx],depth,coded};
}
}
