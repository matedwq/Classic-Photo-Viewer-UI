#include "av1_tile_residual.hpp"
#include <algorithm>
#include <iostream>
namespace {
using namespace cpv;
void check(bool x){if(!x)throw std::runtime_error("AV1 residual traversal mismatch");}
template<class F>void reject(F f){try{f();}catch(const std::runtime_error&){return;}throw std::runtime_error("AV1 residual invalid input accepted");}
Av1LeafPrefix leaf(const Av1Sequence& s,const Av1FramePrefix& f,unsigned r,unsigned c,unsigned w,unsigned h,unsigned sz,bool skip=false,bool lossless=false){
    Av1LeafPrefix l;
    l.geometry={r,c,w,h,std::min(w,f.mi_cols-c),std::min(h,f.mi_rows-r)};
    l.block.mi_width=w;l.block.mi_height=h;l.block.skip=skip;l.block.lossless=lossless;l.block.qindex=100;
    l.modes.has_chroma=!s.mono&&!(s.sy&&h==1&&!(r&1))&&!(s.sx&&w==1&&!(c&1));
    l.modes.y_mode=0;l.modes.uv_mode=l.modes.has_chroma?0:-1;
    const auto g=av1_coeff_geometry(sz);l.tx={false,sz,g.width,g.height,0,0};
    return l;
}
void same_state(const Av1RangeDecoder& a,const Av1RangeDecoder& b){
    const auto x=a.state(),y=b.state();check(x.range==y.range&&x.value==y.value&&x.remaining==y.remaining&&x.symbols==y.symbols&&x.input_bits==y.input_bits);
}
void same_tx(const Av1ResidualTx& a,const Av1ResidualTx& b){
    check(a.plane==b.plane&&a.row==b.row&&a.col==b.col&&a.size==b.size&&a.visible_width==b.visible_width&&a.visible_height==b.visible_height&&a.block_width==b.block_width&&a.block_height==b.block_height);
}
void same_coeff(const Av1SignedCoefficients& a,const Av1SignedCoefficients& b){
    check(a.tx_size==b.tx_size&&a.tx_type==b.tx_type&&a.eob==b.eob&&a.values==b.values&&a.neighbor.dc==b.neighbor.dc&&a.neighbor.level==b.neighbor.level);
}
void geometry(){
    Av1Sequence s;s.depth=8;s.sb128=1;s.sx=s.sy=1;
    Av1FramePrefix f;f.mi_rows=f.mi_cols=32;
    auto v=av1_residual_plan(s,f,leaf(s,f,0,0,32,32,4));
    check(v.size()==12);
    for(unsigned cy=0;cy<2;++cy)for(unsigned cx=0;cx<2;++cx)for(unsigned p=0;p<3;++p){
        const unsigned i=(cy*2+cx)*3+p,step=p?8:16;
        same_tx(v[i],{p,cy*step,cx*step,p?3u:4u,step,step,p?64u:128u,p?64u:128u});
    }
    f.mi_rows=26;f.mi_cols=22;v=av1_residual_plan(s,f,leaf(s,f,0,0,32,32,4));
    check(v.size()==12);same_tx(v[9],{0,16,16,4,6,10,128,128});same_tx(v[11],{2,8,8,3,3,5,64,64});
    f.mi_rows=f.mi_cols=32;
    v=av1_residual_plan(s,f,leaf(s,f,1,1,1,1,0));check(v.size()==3);same_tx(v[1],{1,0,0,0,1,1,4,4});
    check(av1_residual_plan(s,f,leaf(s,f,0,0,1,1,0)).size()==1);
    s.sx=1;s.sy=0;v=av1_residual_plan(s,f,leaf(s,f,0,0,4,2,1));check(v.size()==4&&v[2].size==1);
    reject([&]{(void)av1_residual_plan(s,f,leaf(s,f,0,1,1,2,5));});
    s.sx=s.sy=0;v=av1_residual_plan(s,f,leaf(s,f,0,0,4,16,17));check(v.size()==5&&v[1].size==9&&v[2].size==9);
    v=av1_residual_plan(s,f,leaf(s,f,0,0,2,2,0,false,true));check(v.size()==12);
    Av1Quantization q;q.base_q=100;q.delta_q_present=1;q.segmentation=1;q.feature_enabled[8]=1;q.feature_data[8]=-80;
    Av1FirstBlock b;b.segment=1;b.qindex=50;check(av1_residual_qindex(q,b,true)==20&&av1_residual_qindex(q,b,false)==0);
}
void transform_edges(){
    Av1Sequence s;s.depth=8;s.sb128=1;s.sx=s.sy=1;
    Av1FramePrefix f;f.mi_rows=f.mi_cols=32;
    auto l=leaf(s,f,0,0,32,32,4);
    l.geometry.intra_edges=7;
    auto plan=av1_residual_plan(s,f,l);
    for(unsigned i=0;i<plan.size();++i){
        const auto e=av1_transform_edges(s,l,plan[i]);
        check(e.top_right==(i/3!=3)&&e.bottom_left==(i/3==0));
    }
    f.mi_rows=26;f.mi_cols=22;l=leaf(s,f,0,0,32,32,4);
    l.geometry.intra_edges=0;
    plan=av1_residual_plan(s,f,l);
    for(unsigned i=0;i<plan.size();++i){
        const auto e=av1_transform_edges(s,l,plan[i]);
        check(e.top_right==(i/3==0||i/3==2)&&e.bottom_left==(i/3==0));
    }
    f.mi_rows=f.mi_cols=32;
    l=leaf(s,f,1,1,1,1,0);l.geometry.intra_edges=4|32;
    plan=av1_residual_plan(s,f,l);
    check(plan.size()==3);
    for(const auto& t:plan){
        const auto e=av1_transform_edges(s,l,t);
        check(e.top_right==bool(t.plane)&&e.bottom_left==bool(t.plane));
    }
    s.sx=s.sy=0;l=leaf(s,f,0,0,2,2,0);l.geometry.intra_edges=0;
    plan=av1_residual_plan(s,f,l);
    for(unsigned i=0;i<4;++i){
        const auto e=av1_transform_edges(s,l,plan[i]);
        check(e.top_right==(i%2==0)&&e.bottom_left==(i==0));
    }
    auto bad=plan.front();bad.row=32;
    reject([&]{(void)av1_transform_edges(s,l,bad);});
    l.modes.use_intrabc=1;
    reject([&]{(void)av1_transform_edges(s,l,plan.front());});
    std::cout<<"AV1 transform edge permissions: chunk, clipped frame, shared chroma and interior TX PASS\n";
}
void rolling(unsigned sb,unsigned mode,bool adapt,unsigned& units,unsigned& coded,unsigned& skipped){
    Av1Sequence s;s.depth=8;s.sb128=sb==32;s.mono=mode==0;s.sx=s.sy=mode==1;
    Av1FramePrefix f;f.mi_rows=f.mi_cols=sb*3;f.width=f.height=f.upscaled_width=f.mi_cols*4;
    const unsigned r0=sb,c0=sb,r1=3*sb,c1=3*sb;
    Av1Quantization q;q.base_q=100;Av1FilterHeader h;h.tx_mode=1;
    std::vector<std::uint8_t> raw(65536); // deterministic zero stream: nonzero EOB, positive coefficients
    Av1RangeDecoder a(raw,adapt),b(raw,adapt);Av1ResidualState reader(s,f,q,h,r0,r1,c0,c1);Av1ResidualCdfs ref(q.base_q);
    // Full plane row/column contexts: reference does not use rolling bands.
    std::array<std::vector<Av1CoeffNeighbor>,3> above,left;
    for(unsigned p=0;p<(s.mono?1u:3u);++p){above[p].resize(f.mi_cols>>(p?s.sx:0));left[p].resize(f.mi_rows>>(p?s.sy:0));}
    for(unsigned sr=r0;sr<r1;sr+=sb)for(unsigned sc=c0;sc<c1;sc+=sb){
        reader.begin_sb(sr,sc);
        for(unsigned r=sr;r<sr+sb;r+=4)for(unsigned c=sc;c<sc+sb;c+=4){
            const bool skip=((r+c)/4)%3==0,lossless=((r+c)/4)%5==0;
            auto l=leaf(s,f,r,c,4,4,lossless?0u:2u,skip,lossless);
            const auto plan=av1_residual_plan(s,f,l);std::size_t i=0;
            reader.read(a,l,[&](const Av1LeafPrefix&,const Av1ResidualUnit& u){
                check(i<plan.size());const auto& t=plan[i++];same_tx(t,u.geometry);
                auto aa=std::span<Av1CoeffNeighbor>(above[t.plane]).subspan(t.col,t.visible_width);
                auto bb=std::span<Av1CoeffNeighbor>(left[t.plane]).subspan(t.row,t.visible_height);
                Av1SignedCoefficients v{t.size,0,0,std::vector<std::int32_t>(av1_coeff_geometry(t.size).count),{}};
                if(!skip)v=ref.read(b,{t.size,t.plane,t.block_width,t.block_height,aa,bb},false,lossless,100,0,-1,0);
                check(u.skipped==skip);same_coeff(u.coeff,v);
                std::fill(aa.begin(),aa.end(),v.neighbor);std::fill(bb.begin(),bb.end(),v.neighbor);
                same_state(a,b);++units;if(skip)++skipped;else ++coded;
            });check(i==plan.size());
        }
    }
    reject([&]{reader.begin_sb(r1,c0);});same_state(a,b);
}
void integrated(unsigned sb,bool mono,bool ff,unsigned& leaves,unsigned& txs){
    Av1Sequence s;s.depth=8;s.sb128=sb==32;s.mono=mono;s.sx=s.sy=!mono;
    Av1FramePrefix f;f.mi_rows=f.mi_cols=2*sb;f.width=f.height=f.upscaled_width=f.mi_cols*4;
    Av1Quantization q;q.base_q=100;Av1FilterHeader h;h.tx_mode=1;
    std::vector<std::uint8_t> raw(65536,ff?255:0);Av1RangeDecoder d(raw,false);
    Av1TileResidualReader reader(d,s,f,q,h,0,f.mi_rows,0,f.mi_cols);
    unsigned n=0,sbs=0,nonzero=0;
    while(reader.next([&](const Av1LeafPrefix& l,const Av1ResidualUnit& u){
        check(u.skipped==(l.block.skip!=0));check(u.coeff.values.size()==av1_coeff_geometry(u.geometry.size).count);
        ++n;if(u.coeff.eob)++nonzero;
    },[&](unsigned,unsigned,std::span<const Av1RestorationUnit>){++sbs;})){}
    check(sbs==4&&n>0&&reader.stats().superblocks==4);
    if(!ff)check(nonzero>0&&reader.stats().leaves==4);else check(nonzero==0);
    leaves+=reader.stats().leaves;txs+=n;
    const auto st=d.state();check(!reader.next({}));check(d.state().symbols==st.symbols);
}
void inter_residual(){
    // Mixed split: four 16x16 leaves in the top-left quadrant, then
    // three 32x32 leaves. Chroma follows luma within the same chunk.
    Av1Sequence s;s.depth=8;s.sx=s.sy=1;
    Av1FramePrefix f;f.mi_rows=f.mi_cols=16;f.width=f.height=f.upscaled_width=64;
    auto l=leaf(s,f,0,0,16,16,2);l.modes.use_intrabc=1;
    l.inter_tx.width=l.inter_tx.height=16;l.inter_tx.sizes.assign(256,3);
    for(unsigned y=0;y<8;++y)for(unsigned x=0;x<8;++x)l.inter_tx.sizes[y*16+x]=2;
    const auto plan=av1_residual_plan(s,f,l);
    check(plan.size()==9);
    const unsigned rows[]{0,0,4,4,0,8,8},cols[]{0,4,0,4,8,0,8};
    for(unsigned i=0;i<7;++i)same_tx(plan[i],{0,rows[i],cols[i],i<4?2u:3u,i<4?4u:8u,i<4?4u:8u,64,64});
    same_tx(plan[7],{1,0,0,3,8,8,32,32});same_tx(plan[8],{2,0,0,3,8,8,32,32});
    Av1Quantization q;q.base_q=100;Av1FilterHeader h;h.tx_mode=2;
    std::array<std::uint8_t,8192> raw{};Av1RangeDecoder d(raw,false);
    Av1ResidualState state(s,f,q,h,0,16,0,16);state.begin_sb(0,0);
    unsigned n=0;
    state.read(d,l,[&](const Av1LeafPrefix&,const Av1ResidualUnit& u){
        same_tx(u.geometry,plan.at(n++));check(!u.skipped&&u.coeff.tx_type==9&&u.coeff.eob==1&&u.coeff.values[0]==1);
    });check(n==9&&d.state().symbols==43); // 7 luma * 5 + 2 chroma * 4
    l.block.skip=1;l.inter_tx.sizes.assign(256,4);l.tx={false,4,64,64,0,0};
    Av1RangeDecoder z(raw,false);Av1ResidualState skip(s,f,q,h,0,16,0,16);skip.begin_sb(0,0);n=0;
    skip.read(z,l,[&](const Av1LeafPrefix&,const Av1ResidualUnit& u){check(u.skipped&&!u.coeff.eob&&!u.coeff.neighbor.level&&!u.coeff.neighbor.dc);++n;});
    check(n==3&&z.state().symbols==0);
    l.inter_tx.sizes.pop_back();reject([&]{(void)av1_residual_plan(s,f,l);});
}
void inter_tile(){
    struct Case{std::array<std::uint8_t,32> raw;bool adapt;std::array<unsigned,5> state;};
    constexpr Case cases[]={
        {{10,208,212,235,84,52,86,16,0,0,0,0,0,7,131,241,44,223,128,0,0,0,0,0,0,0,0,0,0,0,0,0},false,{75,56192,28096,111,145}},
        {{10,208,135,198,106,202,88,0,0,0,0,79,81,198,22,192,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0},true,{75,41368,20684,134,122}}
    };
    for(const auto& v:cases){
        Av1Sequence s;s.depth=8;s.mono=1;
        Av1FramePrefix f;f.intrabc=1;f.screen_tools=1;f.mi_rows=16;f.mi_cols=128;f.height=64;f.width=f.upscaled_width=512;
        Av1Quantization q;q.base_q=100;Av1FilterHeader h;h.tx_mode=2;
        Av1RangeDecoder d(v.raw,v.adapt);Av1TileResidualReader reader(d,s,f,q,h,0,16,0,128);
        unsigned n=0,active=0,skipped=0;
        while(reader.next([&](const Av1LeafPrefix& l,const Av1ResidualUnit& u){
            const unsigned sb=l.geometry.col/16;
            check(l.modes.use_intrabc==unsigned(sb==5||sb==6));
            if(sb==5){
                check(u.geometry.size==3&&u.coeff.eob==1&&u.coeff.tx_type==9&&u.coeff.values[0]==1);
                check(std::count_if(u.coeff.values.begin(),u.coeff.values.end(),[](auto x){return x!=0;})==1);++active;
            }else check(!u.coeff.eob&&u.coeff.tx_type==0);
            check(u.skipped==(sb==6));if(u.skipped)++skipped;++n;
        })){}
        check(reader.stats().leaves==8&&n==11&&active==4&&skipped==1);
        const auto st=d.state();
        check(st.symbols==v.state[0]&&st.range==v.state[1]&&st.value==v.state[2]&&st.remaining==v.state[3]&&st.input_bits==v.state[4]);
    }
}
} // namespace
int main(){try{
    inter_residual();inter_tile();
    geometry();transform_edges();unsigned units=0,coded=0,skipped=0,leaves=0,txs=0;
    for(unsigned sb:{16u,32u})for(unsigned mode=0;mode<3;++mode)for(bool adapt:{false,true})rolling(sb,mode,adapt,units,coded,skipped);
    for(unsigned sb:{16u,32u})for(bool mono:{false,true})for(bool ff:{false,true})integrated(sb,mono,ff,leaves,txs);
    check(coded>0&&skipped>0&&units==coded+skipped);
    std::cout<<"AV1 residual traversal: 12 rolling fixtures, "<<units<<" transforms ("<<coded<<" coded, "<<skipped<<" skipped), 8 integrated tiles, "<<leaves<<" leaves, "<<txs<<" tile transforms, inter residual geometry and active IntraBC tiles PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
