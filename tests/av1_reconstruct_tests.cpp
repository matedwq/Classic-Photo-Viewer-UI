#include "av1_reconstruct.hpp"
#include "av1_prefilter_frame.hpp"
#include <algorithm>
#include <array>
#include <iostream>
#include <stdexcept>
namespace {
using namespace cpv;
void check(bool v){if(!v)throw std::runtime_error("AV1 reconstruction test");}
template<class F>void reject(F f){try{f();}catch(const std::runtime_error&){return;}throw std::runtime_error("invalid reconstruction accepted");}
void frame_test(){
    Av1Sequence s;s.depth=10;s.mono=1;s.sx=s.sy=1;
    Av1FramePrefix f;f.width=65;f.height=7;f.mi_cols=18;f.mi_rows=2;
    Av1Quantization q;Av1TileLayout layout;layout.col_starts={0,16,18};layout.row_starts={0,2};
    Av1TileReconstruction left(s,f,q,0,2,0,16),right(s,f,q,0,2,16,18);
    auto fill=[&](Av1TileReconstruction& tile,unsigned x0,unsigned x1){
        for(unsigned y=0;y<2;++y)for(unsigned x=x0;x<x1;++x){
            Av1LeafPrefix l;l.geometry={y,x,1,1,1,1,0};l.block.mi_width=l.block.mi_height=1;
            l.block.skip=1;l.block.lossless=1;l.modes.y_mode=0;l.tx.size=0;l.tx.width=l.tx.height=4;
            Av1ResidualUnit u;u.geometry={0,y,x,0,1,1,4,4};u.skipped=true;
            u.coeff={0,0,0,std::vector<std::int32_t>(16),{}};tile.write(l,u);
        }
        tile.finish();
    };
    Av1TileExtent a;a.mi_x1=16;a.mi_y1=2;
    Av1TileExtent b;b.id=b.col=1;b.mi_x0=16;b.mi_x1=18;b.mi_y1=2;
    Av1PrefilterAssembler out(s,f,layout);
    reject([&]{out.add(a,left);});reject([&]{out.finish();});
    fill(left,0,16);fill(right,16,18);
    reject([&]{out.add(b,right);});out.add(a,left);reject([&]{out.add(a,left);});
    reject([&]{out.finish();});out.add(b,right);
    const auto got=out.finish();const auto& p=got.planes[0];
    check(got.plane_count==1&&p.width==65&&p.height==7&&p.stride==72&&p.padded_height==8&&p.pixels.size()==576);
    check(std::all_of(p.pixels.begin(),p.pixels.end(),[](auto v){return v==512;}));
    reject([&]{out.finish();});
    auto invalid=layout;invalid.col_starts={0,8,18};
    reject([&]{Av1PrefilterAssembler wrong(s,f,invalid);});
    std::cout<<"AV1 prefilter frame: odd visible dimensions, two tiles, strict completion PASS\n";
}
void deblock_frame_test(){
    Av1PrefilterFrame frame;frame.sequence.depth=8;frame.sequence.mono=1;
    frame.frame.width=frame.frame.height=16;frame.frame.mi_cols=frame.frame.mi_rows=4;frame.plane_count=1;
    auto& p=frame.planes[0];p.width=p.height=p.stride=p.padded_height=16;p.pixels.resize(256);
    for(unsigned y=0;y<16;++y)for(unsigned x=0;x<16;++x)p.pixels[y*16+x]=100+8*(x>=8)+6*(y>=8);
    const auto original=p.pixels;
    const std::vector<Av1DeblockBoundary> edges{{0,8,8,4,32,Av1DeblockEdge::horizontal},
                                              {0,8,8,4,32,Av1DeblockEdge::vertical}};
    auto expected=original;
    av1_deblock_edge(expected,16,16,16,8,8,Av1DeblockEdge::vertical,8,4,32,0);
    av1_deblock_edge(expected,16,16,16,8,8,Av1DeblockEdge::horizontal,8,4,32,0);
    av1_deblock_frame(frame,{},0);check(p.pixels==original);
    auto duplicate=edges;duplicate.push_back(edges[0]);
    reject([&]{av1_deblock_frame(frame,duplicate,0);});check(p.pixels==original);
    auto invalid=edges;invalid[1].x=0;
    reject([&]{av1_deblock_frame(frame,invalid,0);});check(p.pixels==original);
    av1_deblock_frame(frame,edges,0);check(p.pixels==expected&&p.pixels!=original);
}
void run(){
    frame_test();deblock_frame_test();
    for(unsigned d:{8u,10u,12u}){
        const auto m=static_cast<std::uint16_t>((1u<<d)-1);
        std::array<std::uint16_t,4> p{0,1,m,m},out{};
        const std::array<std::int32_t,4> r{-2147483647,2,2147483647,-2};
        av1_reconstruct_samples(d,p,r,out);check(out==std::array<std::uint16_t,4>{0,3,m,static_cast<std::uint16_t>(m-2)});
        av1_reconstruct_samples(d,p,{},p);check(p[1]==1);
        p[0]=65535;out.fill(17);
        reject([&]{av1_reconstruct_samples(d,p,r,out);});check(out[0]==17);
        Av1Sequence s;s.depth=d;s.mono=1;s.sx=s.sy=1;
        Av1FramePrefix f;f.width=f.height=8;f.mi_rows=f.mi_cols=2;
        Av1Quantization q;
        Av1TileReconstruction tile(s,f,q,0,2,0,2);
        Av1LeafPrefix l;l.geometry={0,0,2,2,2,2,0};l.block.mi_width=l.block.mi_height=2;
        l.block.skip=1;l.block.lossless=1;l.modes.y_mode=0;l.tx.size=0;l.tx.width=l.tx.height=4;
        auto plan=av1_residual_plan(s,f,l);check(plan.size()==4);
        for(const auto& t:plan){Av1ResidualUnit u;u.geometry=t;u.skipped=true;u.coeff={t.size,0,0,std::vector<std::int32_t>(16),{}};tile.write(l,u);}
        tile.finish();const auto a=tile.plane(0);
        for(unsigned y=0;y<8;++y)for(unsigned x=0;x<8;++x)check(a.pixels[y*a.stride+x]==(1u<<(d-1)));
        reject([&]{tile.finish();});
        Av1TileReconstruction broken(s,f,q,0,2,0,2);
        Av1ResidualUnit u;u.geometry=plan.back();u.skipped=true;u.coeff={0,0,0,std::vector<std::int32_t>(16),{}};
        reject([&]{broken.write(l,u);});reject([&]{broken.plane(0);});
    }
    std::cout<<"AV1 native reconstruction clipping, skip, tile readiness and TX order PASS\n";
}
}
int main(){try{run();return 0;}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
