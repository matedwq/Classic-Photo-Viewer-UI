#include "av1_tile_prefix.hpp"
#include <algorithm>
#include <iostream>
namespace {
void check(bool x){if(!x)throw std::runtime_error("AV1 tile prefix mismatch");}
template<class F>void reject(F f){try{f();}catch(const std::runtime_error&){return;}throw std::runtime_error("AV1 tile prefix accepted invalid state");}
using namespace cpv;
void state_equal(const Av1RangeDecoder& a,const Av1RangeDecoder& b){
    const auto x=a.state(),y=b.state();
    check(x.range==y.range&&x.value==y.value&&x.remaining==y.remaining&&x.symbols==y.symbols&&x.input_bits==y.input_bits);
}
void map_equal(const Av1PaletteMap& a,const Av1PaletteMap& b){
    check(a.width==b.width&&a.height==b.height&&a.visible_width==b.visible_width&&a.visible_height==b.visible_height&&a.indices==b.indices);
}
void leaf_equal(const Av1LeafPrefix& a,const Av1LeafPrefix& b){
    auto l=a.geometry,k=b.geometry;
    check(l.row==k.row&&l.col==k.col&&l.width==k.width&&l.height==k.height&&l.visible_width==k.visible_width&&l.visible_height==k.visible_height);
    const auto& x=a.block;const auto& y=b.block;
    check(x.mi_width==y.mi_width&&x.mi_height==y.mi_height&&x.segment==y.segment&&x.skip==y.skip&&x.lossless==y.lossless&&x.qindex==y.qindex&&x.cdef_index==y.cdef_index&&x.delta_lf==y.delta_lf&&x.skip_count==y.skip_count&&x.segment_count==y.segment_count&&x.delta_q_count==y.delta_q_count&&x.delta_lf_count==y.delta_lf_count);
    const auto& m=a.modes;const auto& n=b.modes;
    check(m.use_intrabc==n.use_intrabc&&m.has_chroma==n.has_chroma&&m.cfl_allowed==n.cfl_allowed&&m.y_mode==n.y_mode&&m.uv_mode==n.uv_mode&&m.angle_y==n.angle_y&&m.angle_uv==n.angle_uv&&m.alpha_u==n.alpha_u&&m.alpha_v==n.alpha_v);
    check(a.tools.y==b.tools.y&&a.tools.u==b.tools.u&&a.tools.v==b.tools.v&&a.tools.filter_mode==b.tools.filter_mode&&a.tools.deferred_intrabc==b.tools.deferred_intrabc);
    check(a.maps.deferred_intrabc==b.maps.deferred_intrabc);map_equal(a.maps.y,b.maps.y);map_equal(a.maps.uv,b.maps.uv);
    const auto& t=a.tx;const auto& u=b.tx;
    check(t.deferred_intrabc==u.deferred_intrabc&&t.size==u.size&&t.width==u.width&&t.height==u.height&&t.depth==u.depth&&t.coded_depth==u.coded_depth);
}
struct RefLeaf{int mode{-1};unsigned tw{},th{};std::vector<unsigned> y,u;};
struct Event{Av1LeafPrefix leaf;Av1RangeState before;unsigned residual{};};
struct SbEvent{unsigned r{},c{};std::vector<Av1RestorationUnit> units;};
void restoration_equal(const SbEvent& a,unsigned r,unsigned c,std::span<const Av1RestorationUnit> b){
    check(a.r==r&&a.c==c&&a.units.size()==b.size());
    for(std::size_t i=0;i<b.size();++i){const auto& x=a.units[i];const auto& y=b[i];check(x.plane==y.plane&&x.row==y.row&&x.col==y.col&&x.type==y.type&&x.sgr_set==y.sgr_set&&x.wiener==y.wiener&&x.sgr==y.sgr);}
}
void fixture(unsigned sb,unsigned variant,unsigned kind,bool adapt,unsigned& leaves,unsigned& sbs,unsigned& palettes,unsigned& restorations){
    const unsigned r0=variant==2?sb:0,c0=variant==2?sb:0,r1=r0+2*sb-(variant==1?6:0),c1=c0+2*sb-(variant==1?10:0),w=c1-c0;
    Av1Sequence s;s.depth=8;s.sb128=sb==32;s.mono=variant==0;s.sx=s.sy=variant==1;s.cdef=variant!=0;s.filter_intra=variant==2;
    Av1FramePrefix f;f.mi_rows=r1;f.mi_cols=c1;f.height=r1*4;f.width=f.upscaled_width=c1*4;f.screen_tools=variant==2;
    Av1Quantization q;q.base_q=100;q.delta_q_present=variant!=0;q.delta_lf_present=variant!=0;q.delta_lf_multi=1;
    Av1FilterHeader h;h.tx_mode=variant==0?1:2;h.cdef_bits=2;
    if(variant==0){h.restoration_type[0]=1;h.restoration_size[0]=64;}
    std::vector<std::uint8_t> raw(65536);std::uint32_t rng=sb*1234567u+variant*918273u+kind*32771u;
    for(auto& x:raw){rng=rng*1664525u+1013904223u;x=static_cast<std::uint8_t>(kind==0?0:kind==1?255:rng>>24);}
    Av1RangeDecoder a(raw,adapt),b(raw,adapt);
    Av1TilePrefixReader reader(a,s,f,q,h,r0,r1,c0,c1);
    // Independent orchestration using a full MI grid of references; shares the
    // separately qualified syntax primitives, not an external bitstream oracle.
    Av1PartitionWalker walker(r0,r1,c0,c1,s.sb128!=0);Av1BlockState bs(s,f,q,h,r0,r1,c0,c1);
    Av1RestorationState rs;Av1IntraModeCdfs modes;Av1IntraToolCdfs tools;Av1PaletteMapCdfs maps;Av1IntraTxCdfs tx;
    std::vector<RefLeaf> grid((r1-r0)*w);
    auto cell=[&](unsigned r,unsigned c)->RefLeaf&{return grid[(r-r0)*w+c-c0];};
    std::vector<Event> expected;std::vector<SbEvent> expected_sb;
    while(walker.next(b,[&](unsigned r,unsigned c){bs.begin_sb(r,c);expected_sb.push_back({r,c,read_av1_restoration(b,rs,s,f,h,r,c)});},
        [&](const Av1PartitionLeaf& l){
            const auto r=l.row,c=l.col;const auto u=r==r0?RefLeaf{}:cell(r-1,c),v=c==c0?RefLeaf{}:cell(r,c-1);
            Av1LeafPrefix p;p.geometry=l;p.block=bs.read(b,l);p.modes=read_av1_intra_modes(b,modes,s,f,p.block,r,c,u.mode,v.mode);
            p.tools=read_av1_intra_tools(b,tools,s,f,p.block,p.modes,r,{u.y,v.y,u.u,v.u});
            p.maps=read_av1_palette_maps(b,maps,s,f,p.block,p.tools,r,c);
            p.tx=read_av1_intra_tx_size(b,tx,p.block,h,p.maps,u.tw,v.th);
            const auto before=b.state();const unsigned bits=b.literal(3);
            for(unsigned y=r;y<r+l.visible_height;++y)for(unsigned x=c;x<c+l.visible_width;++x){check(cell(y,x).mode==-1);cell(y,x)={p.modes.y_mode,p.tx.width,p.tx.height,p.tools.y,p.tools.u};}
            expected.push_back({std::move(p),before,bits});
        })){}
    std::size_t index=0,sbi=0;
    auto consume=[&](Av1RangeDecoder& d,const Av1LeafPrefix& p){
        check(&d==&a&&index<expected.size()&&sbi>0);
        const auto& e=expected[index++];leaf_equal(p,e.leaf);
        const auto t=d.state();check(t.range==e.before.range&&t.value==e.before.value&&t.symbols==e.before.symbols&&t.remaining==e.before.remaining&&t.input_bits==e.before.input_bits);
        check(d.literal(3)==e.residual);palettes+=unsigned(!p.tools.y.empty())+unsigned(!p.tools.u.empty());
    };
    auto observe=[&](unsigned r,unsigned c,std::span<const Av1RestorationUnit> units){check(sbi<expected_sb.size());restoration_equal(expected_sb[sbi++],r,c,units);restorations+=static_cast<unsigned>(units.size());};
    while(reader.next(consume,observe)){}
    check(index==expected.size()&&sbi==expected_sb.size()&&reader.stats().leaves==index&&reader.stats().superblocks==sbi);
    check(reader.stats().types==walker.stats().types&&reader.stats().contexts==walker.stats().contexts);
    check(std::all_of(grid.begin(),grid.end(),[](const RefLeaf& p){return p.mode>=0;}));state_equal(a,b);
    check(!reader.next(consume,observe));state_equal(a,b);
    if(kind==0&&variant==0){check(index==4&&sbi==4&&a.state().symbols==24+4*(sb/16)*(sb/16));}
    leaves+=static_cast<unsigned>(index);sbs+=static_cast<unsigned>(sbi);
}
}
namespace {
// Frozen and adaptive arithmetic fixtures independently encoded from the
// normative symbol path: five normal blocks, a split IntraBC, a skipped
// IntraBC using its left candidate, then a normal block.
void intrabc_prefix(){
    using namespace cpv;
    struct Case{std::array<std::uint8_t,16> raw;bool adapt;std::array<unsigned,5> state;};
    constexpr Case cases[]={
        {{0,0,2,74,39,195,235,121,112,0,0,0,0,0,0,0},false,{49,61232,30616,60,68}},
        {{0,0,15,172,150,73,62,56,0,0,0,0,0,0,0,0},true,{49,34362,17181,65,63}}
    };
    for(const auto& v:cases){
        Av1Sequence s;s.depth=8;s.mono=1;
        Av1FramePrefix f;f.intrabc=1;f.screen_tools=1;f.mi_rows=16;f.mi_cols=128;f.height=64;f.width=f.upscaled_width=512;
        Av1Quantization q;q.base_q=100;Av1FilterHeader h;h.tx_mode=2;
        Av1RangeDecoder d(v.raw,v.adapt);Av1TilePrefixReader reader(d,s,f,q,h,0,16,0,128);
        unsigned leaves=0;
        while(reader.next([&](Av1RangeDecoder&,const Av1LeafPrefix& p){
            check(p.geometry.row==0&&p.geometry.col==leaves*16&&p.geometry.width==16&&p.geometry.height==16);
            const bool active=leaves==5||leaves==6;
            check(p.modes.use_intrabc==unsigned(active)&&p.block.skip==unsigned(leaves==6));
            check(p.modes.y_mode==0&&p.tools.y.empty());
            if(active){
                check(p.predictor.row==0&&p.predictor.col==-2560&&p.displacement.row==0&&p.displacement.col==-2560);
                check(p.inter_tx.sizes.size()==256);
                check(p.inter_tx.leaves.size()==(leaves==5?4u:1u));
                check(p.inter_tx.coded_splits==(leaves==5?5u:0u));
                check(std::all_of(p.inter_tx.sizes.begin(),p.inter_tx.sizes.end(),[&](int t){return t==(leaves==5?3:4);}));
                check(p.tx.size==(leaves==5?3u:4u)&&p.modes.uv_mode==0);
            }else check(p.inter_tx.sizes.empty()&&p.tx.size==4);
            ++leaves;
        })){}
        check(leaves==8&&reader.stats().leaves==8);
        const auto st=d.state();
        check(st.symbols==v.state[0]&&st.range==v.state[1]&&st.value==v.state[2]&&st.remaining==v.state[3]&&st.input_bits==v.state[4]);
    }
}
}
int main(){try{
    intrabc_prefix();
    unsigned leaves=0,sbs=0,palettes=0,restorations=0;
    for(unsigned sb:{16u,32u})for(unsigned variant=0;variant<3;++variant)for(unsigned kind:{0u,2u})for(bool adapt:{false,true})
        fixture(sb,variant,kind,adapt,leaves,sbs,palettes,restorations);
    check(sbs==96&&leaves>=sbs&&restorations>0);
    cpv::Av1Sequence s;s.depth=8;s.mono=1;cpv::Av1FramePrefix f;f.mi_rows=f.mi_cols=16;f.height=f.width=f.upscaled_width=64;
    cpv::Av1Quantization q;q.base_q=100;cpv::Av1FilterHeader h;h.tx_mode=1;
    std::array<std::uint8_t,128> raw{};cpv::Av1RangeDecoder d(raw,true);cpv::Av1TilePrefixReader reader(d,s,f,q,h,0,16,0,16);
    reject([&]{reader.next({});});check(d.state().symbols==0);
    reject([&]{reader.next([](auto&,const auto&){throw std::runtime_error("residual failure");});});
    const auto failed=d.state();reject([&]{reader.next([](auto&,const auto&){});});check(d.state().symbols==failed.symbols);
    raw.fill(255);f.intrabc=1;cpv::Av1RangeDecoder e(raw,false);cpv::Av1TilePrefixReader ibc(e,s,f,q,h,0,16,0,16);
    unsigned invalid_callbacks=0;
    reject([&]{ibc.next([&](auto&,const auto&){++invalid_callbacks;});});check(!invalid_callbacks);
    std::cout<<"AV1 tile prefix: 24 orchestration fixtures, "<<sbs<<" SBs, "<<leaves<<" leaves, "<<palettes<<" palettes, "<<restorations<<" restoration units, full-grid parity, active IntraBC prefix and mandatory residual callback PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
