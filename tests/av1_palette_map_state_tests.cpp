#include "av1_palette_map.hpp"
#include <iostream>
#include <algorithm>
namespace {
struct Fixture{std::array<unsigned,5> args;std::array<std::int64_t,6> expected;};
constexpr Fixture fixtures[]={
    {{918273,0,0,0,0},{3754217461u,6960,37868,37867,130074,998}},
    {{1836546,1,1,0,0},{4268617760u,6992,63806,0,127959,3113}},
    {{2754819,2,0,0,0},{358935260u,6974,36392,11140,122898,8174}},
    {{3673092,2,1,0,0},{108346429u,6974,33814,6573,124349,6723}},
    {{4591365,0,0,1,0},{127234085u,5232,58384,58383,130268,804}},
    {{5509638,1,1,1,0},{45625780u,5264,65240,0,128226,2846}},
    {{6427911,2,0,1,0},{3358711030u,5248,46558,30129,124879,6193}},
    {{7346184,2,1,1,0},{1032881027u,5247,36832,1821,125020,6052}},
    {{8264457,0,0,1,1},{1917785829u,4368,63280,63279,130390,682}},
    {{9182730,1,1,1,1},{3718552335u,4400,50768,0,128539,2533}},
    {{10101003,2,0,1,1},{2656807028u,4383,46688,30422,126236,4836}},
    {{11019276,2,1,1,1},{1386484892u,4383,38528,20587,126746,4326}}
};
}
int main(){try{
    unsigned id=0;
    for(const auto& f:fixtures){
        ++id;const auto [seed,kind,adapt,sx,sy]=f.args;
        std::vector<std::uint8_t> bytes(16384);std::uint32_t rng=seed,hash=2166136261u;
        for(auto& x:bytes){rng=rng*1664525u+1013904223u;x=static_cast<std::uint8_t>(kind==0?0:kind==1?255:rng>>24);}
        cpv::Av1Sequence s;s.sx=sx;s.sy=sy;s.mono=0;
        cpv::Av1RangeDecoder d(bytes,adapt!=0);cpv::Av1PaletteMapCdfs bank;
        auto add=[&](std::uint32_t v){hash=(hash^v)*16777619u;};
        for(unsigned i=0;i<28;++i){
            const unsigned n=2+i%7,bw=i%2?4:2,bh=i%3?2:4;
            cpv::Av1FirstBlock b;b.mi_width=bw;b.mi_height=bh;
            cpv::Av1FramePrefix frame;frame.mi_cols=i%4==0?2:bw;frame.mi_rows=i%5==0?2:bh;
            cpv::Av1IntraTools t;t.y.resize(n);t.u.resize(n);t.v.resize(n);
            const auto p=cpv::read_av1_palette_maps(d,bank,s,frame,b,t,0,0);
            for(const auto* m:{&p.y,&p.uv}){add(m->width);add(m->height);add(m->visible_width);add(m->visible_height);for(auto v:m->indices)add(v);}
        }
        for(const auto& p:bank.rows)for(const auto& n:p)for(const auto& c:n)for(auto v:c)add(v);
        const auto state=d.state();const std::array<std::int64_t,6> actual{hash,static_cast<std::int64_t>(state.symbols),state.range,state.value,state.remaining,static_cast<std::int64_t>(state.input_bits)};
        if(actual!=f.expected){std::cerr<<"fixture "<<id<<" expected:";for(auto x:f.expected)std::cerr<<' '<<x;std::cerr<<" actual:";for(auto x:actual)std::cerr<<' '<<x;std::cerr<<'\n';throw std::runtime_error("AV1 persistent palette map fixture mismatch");}
    }
    std::cout<<"AV1 palette map state: "<<std::size(fixtures)<<" fixtures, 672 maps, persistent plane/size/context CDF PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
