#include "av1_tile_group.hpp"
#include <iostream>
namespace {
void check(bool ok){if(!ok)throw std::runtime_error("AV1 tile group mismatch");}
template<class F>void reject(F fn){try{fn();}catch(const std::runtime_error&){return;}throw std::runtime_error("AV1 accepted invalid tile group");}
void obu(std::vector<std::uint8_t>& out,unsigned type,std::initializer_list<std::uint8_t> data){
    out.push_back(static_cast<std::uint8_t>((type<<3)|2));out.push_back(static_cast<std::uint8_t>(data.size()));out.insert(out.end(),data);
}
}
int main(){try{
    cpv::Av1TileLayout l;l.col_starts={0,16,30};l.row_starts={0,16,20};l.cols_log2=l.rows_log2=1;l.size_bytes=2;
    const std::uint8_t b[]{0,0,1,0,0xaa,0xbb,0,0,0xcc,2,0,0x11,0x22,0x33,0x44};
    auto g=cpv::parse_av1_tile_group(b,l,1,sizeof(b)-1,true);
    check(g.start==0&&g.end==3&&g.header_bytes==1&&g.tiles.size()==4);
    check(g.tiles[0].offset==4&&g.tiles[0].size==2&&g.tiles[1].offset==8&&g.tiles[1].size==1&&g.tiles[2].offset==11&&g.tiles[2].size==3&&g.tiles[3].offset==14&&g.tiles[3].size==1);
    check(g.tiles[3].row==1&&g.tiles[3].col==1&&g.tiles[3].mi_x0==16&&g.tiles[3].mi_x1==30&&g.tiles[3].mi_y1==20);
    const std::uint8_t split[]{0x88,0,0,0xaa,0xbb}; // explicit 0..1
    g=cpv::parse_av1_tile_group(split,l,0,sizeof(split),false);check(g.start==0&&g.end==1&&g.tiles[0].size==1&&g.tiles[1].size==1);
    reject([&]{(void)cpv::parse_av1_tile_group(split,l,0,sizeof(split),true);});
    const std::uint8_t badpad[]{0x89,0,0,1,2},badorder[]{0xe0,1},badlen[]{0,255,255,1};
    for(auto d:{std::span<const std::uint8_t>(badpad),std::span<const std::uint8_t>(badorder),std::span<const std::uint8_t>(badlen)})
        reject([&]{(void)cpv::parse_av1_tile_group(d,l,0,d.size(),false);});
    for(std::size_t n=0;n<sizeof(b)-1;++n)reject([&]{(void)cpv::parse_av1_tile_group(b,l,1,n,true);});
    std::vector<std::uint8_t> item;obu(item,1,{0x80});obu(item,3,{0x80});
    obu(item,4,{0x88,0,0,0x11,0x22});obu(item,4,{0xd8,0,0,0x33,0x44});
    auto groups=cpv::collect_av1_tile_groups(item,l,1);
    check(groups.size()==2&&groups[0].end==1&&groups[1].start==2&&groups[1].end==3&&groups[1].tiles.back().size==1);
    auto missing=item;missing.resize(13);reject([&]{(void)cpv::collect_av1_tile_groups(missing,l,1);});
    auto duplicate=item;duplicate[15]=0x88;reject([&]{(void)cpv::collect_av1_tile_groups(duplicate,l,1);});
    auto one=l;one.col_starts={0,10};one.row_starts={0,12};one.cols_log2=one.rows_log2=one.size_bytes=0;
    std::vector<std::uint8_t> single;obu(single,1,{0x80});obu(single,6,{0x80,0x55,0xaa});
    groups=cpv::collect_av1_tile_groups(single,one,1);check(groups.size()==1&&groups[0].header_bytes==0&&groups[0].tiles[0].size==2&&groups[0].tiles[0].offset==6);
    reject([&]{(void)cpv::collect_av1_tile_groups(single,one,3);});
    std::cout<<"AV1 tile group: embedded/split, ordered coverage, LE lengths, geometry and bounded rejection PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
