#include "av1_reconstruct.hpp"
#include <algorithm>
#include <array>
#include <iostream>
#include <stdexcept>
namespace {
using namespace cpv;
void check(bool v){if(!v)throw std::runtime_error("AV1 reconstruction test");}
template<class F>void reject(F f){try{f();}catch(const std::runtime_error&){return;}throw std::runtime_error("invalid reconstruction accepted");}
void run(){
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
