#include "av1_intra_prefix.hpp"
#include <iostream>
namespace {
struct Fixture{std::array<unsigned,7> args;std::array<std::int64_t,6> expected;};
constexpr Fixture fixtures[]={
    {{918273,0,0,1,0,0,0},{1679988602u,100,50448,50447,32576,192}},
    {{1836546,1,1,1,0,0,0},{509791184u,100,54592,0,32326,442}},
    {{2754819,2,0,1,0,0,0},{2854806133u,135,36474,24974,32371,397}},
    {{3673092,2,1,1,0,0,0},{348949608u,139,40312,32651,32357,411}},
    {{4591365,0,0,0,0,0,0},{3401113335u,200,32960,32959,32424,344}},
    {{5509638,1,1,0,0,0,0},{4032272526u,467,52952,0,32004,764}},
    {{6427911,2,0,0,0,0,0},{3252266207u,315,55232,23200,31960,808}},
    {{7346184,2,1,0,0,0,0},{1173110552u,324,54532,27434,31930,838}},
    {{8264457,0,0,0,1,0,0},{3554663920u,187,47312,47311,32445,323}},
    {{9182730,1,1,0,1,0,0},{3049178347u,415,64642,0,32024,744}},
    {{10101003,2,0,0,1,0,0},{3124060569u,293,60460,57587,31988,780}},
    {{11019276,2,1,0,1,0,0},{4293022592u,289,33650,16563,31976,792}},
    {{11937549,0,0,0,1,1,0},{2542301212u,181,34428,34427,32451,317}},
    {{12855822,1,1,0,1,1,0},{2403211296u,403,41404,0,32031,737}},
    {{13774095,2,0,0,1,1,0},{2494745173u,278,50840,47641,32009,759}},
    {{14692368,2,1,0,1,1,0},{1366720262u,283,62960,19476,31991,777}},
    {{15610641,0,0,0,1,1,1},{2542301212u,281,35388,35387,32441,327}},
    {{16528914,1,1,0,1,1,1},{4251448114u,100,48794,0,32707,61}},
    {{17447187,2,0,0,1,1,1},{3369033404u,371,58312,44787,32011,757}},
    {{18365460,2,1,0,1,1,1},{3522020907u,387,40668,4270,32008,760}}
};
}
int main(){try{
    unsigned id=0;
    for(const auto& f:fixtures){
        ++id;const auto [seed,kind,adapt,mono,sx,sy,ibc]=f.args;
        std::vector<std::uint8_t> bytes(4096);std::uint32_t rng=seed,hash=2166136261u;
        for(auto& x:bytes){rng=rng*1664525u+1013904223u;x=static_cast<std::uint8_t>(kind==0?0:kind==1?255:rng>>24);}
        cpv::Av1Sequence s;s.mono=mono;s.sx=sx;s.sy=sy;
        cpv::Av1FramePrefix frame;frame.mi_rows=frame.mi_cols=32;frame.intrabc=ibc;
        cpv::Av1RangeDecoder d(bytes,adapt!=0);cpv::Av1IntraModeCdfs bank;
        auto add=[&](std::uint32_t v){hash=(hash^v)*16777619u;};
        for(unsigned i=0;i<100;++i){
            cpv::Av1FirstBlock b;b.mi_width=b.mi_height=1u<<((i/25)%4);b.lossless=i%7==0;
            const auto p=cpv::read_av1_intra_modes(d,bank,s,frame,b,i%2,(i/2)%2,(i/5)%5,i%5);
            add(p.use_intrabc);add(p.has_chroma);add(p.cfl_allowed);add(p.y_mode);add(p.uv_mode);add(p.angle_y);add(p.angle_uv);add(p.alpha_u);add(p.alpha_v);
        }
        auto group=[&](const auto& g){for(const auto& row:g)for(auto v:row)add(v);};
        group(bank.y);group(bank.angles);group(bank.uv0);group(bank.uv1);for(auto v:bank.sign)add(v);group(bank.alpha);for(auto v:bank.intrabc)add(v);
        const auto s0=d.state();const std::array<std::int64_t,6> actual{hash,static_cast<std::int64_t>(s0.symbols),s0.range,s0.value,s0.remaining,static_cast<std::int64_t>(s0.input_bits)};
        if(actual!=f.expected){std::cerr<<"fixture "<<id<<" expected:";for(auto x:f.expected)std::cerr<<' '<<x;std::cerr<<" actual:";for(auto x:actual)std::cerr<<' '<<x;std::cerr<<'\n';throw std::runtime_error("AV1 intra mode state fixture mismatch");}
    }
    std::cout<<"AV1 intra mode state: "<<std::size(fixtures)<<" fixtures, 2000 prefixes, 25 luma contexts, shared angles and persistent CDF PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
