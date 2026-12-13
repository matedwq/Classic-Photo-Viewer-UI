#include "av1_coeff_signs.hpp"
#include <algorithm>
#include <iostream>
namespace {
void check(bool x){if(!x)throw std::runtime_error("AV1 coefficient sign mismatch");}
template<class F>void reject(F f){try{f();}catch(const std::runtime_error&){return;}throw std::runtime_error("AV1 invalid signed coefficient accepted");}
struct Fixture{std::array<unsigned,4> args;std::array<std::int64_t,6> expected;};
constexpr Fixture cases[]={
    {{918273,0,0,0},{1580825541u,31791,39432,39431,492455,31833}},
    {{1836546,1,0,0},{4078153698u,33910,41224,0,490385,33903}},
    {{2754819,2,0,0},{3032188101u,38120,34312,28690,486153,38135}},
    {{3673092,2,1,0},{2597792057u,38338,42760,22648,485971,38317}},
    {{4591365,0,0,1},{3544250099u,31794,50184,50183,492451,31837}},
    {{5509638,1,0,1},{686153973u,33912,54536,0,490383,33905}},
    {{6427911,2,0,1},{1164751547u,38224,65288,43109,486051,38237}},
    {{7346184,2,1,1},{3470707281u,38048,63496,40785,486232,38056}},
    {{8264457,0,0,2},{3361339089u,31796,65288,65287,492449,31839}},
    {{9182730,1,0,2},{2603635702u,33914,44552,0,490381,33907}},
    {{10101003,2,0,2},{2858561900u,38030,38664,4201,486249,38039}},
    {{11019276,2,1,2},{1909758228u,38210,55560,4359,486063,38225}}
};
void boundary(std::span<const std::uint8_t> raw,int value,unsigned category,unsigned level,unsigned symbols){
    cpv::Av1RangeDecoder d(raw,false);cpv::Av1CoeffSignCdfs bank;
    cpv::Av1CoeffContext c{0,0,4,4,{},{}};cpv::Av1CoeffLevels in{0,0,1,std::vector<std::uint8_t>(16)};in.levels[0]=15;
    const auto v=bank.read(d,c,in);
    check(v.values[0]==value&&v.neighbor.dc==category&&v.neighbor.level==level&&d.state().symbols==symbols);
}
}
int main(){try{
    unsigned id=0;
    for(const auto& f:cases){
        ++id;const auto [seed,kind,adapt,variant]=f.args;
        std::vector<std::uint8_t> raw(65536);std::uint32_t rng=seed,hash=2166136261u;
        for(auto& x:raw){rng=rng*1664525u+1013904223u;x=static_cast<std::uint8_t>(kind==0?0:kind==1?255:rng>>24);}
        cpv::Av1RangeDecoder d(raw,adapt!=0);cpv::Av1CoeffSignCdfs bank;
        auto add=[&](std::uint32_t v){hash=(hash^v)*16777619u;};
        for(unsigned sz=0;sz<19;++sz)for(unsigned plane=0;plane<3;++plane)for(unsigned type:{0u,10u,11u}){
            const auto g=cpv::av1_coeff_geometry(sz);if(type&&std::max(g.coded_width,g.coded_height)>16)continue;
            const auto scan=cpv::av1_coeff_scan(sz,type);
            const unsigned ends[]{0,1,g.count/4,g.count};
            for(unsigned k=0;k<4;++k){
                const unsigned eob=ends[k],ctx=(sz+plane+k+variant)%3;
                cpv::Av1CoeffNeighbor a{7,ctx==0?1u:ctx},b{8,ctx==0?2u:0u};
                cpv::Av1CoeffContext c{sz,plane,g.width,g.height,std::span<const cpv::Av1CoeffNeighbor>(&a,1),std::span<const cpv::Av1CoeffNeighbor>(&b,1)};
                check(cpv::av1_dc_sign_context(c)==ctx);
                cpv::Av1CoeffLevels in{sz,type,eob,std::vector<std::uint8_t>(g.count)};
                for(unsigned i=0;i<eob;++i){unsigned v=(i*7+sz*3+plane+type+variant)%16;if(kind==0&&v==15)v=14;if(i==eob-1&&!v)v=1;in.levels[scan[i]]=static_cast<std::uint8_t>(v);}
                const auto v=bank.read(d,c,in);
                check(v.tx_size==sz&&v.tx_type==type&&v.eob==eob&&v.values.size()==g.count);
                add(sz);add(type);add(eob);add(v.neighbor.level);add(v.neighbor.dc);
                for(auto x:v.values)add(static_cast<std::uint32_t>(x));
            }
        }
        for(const auto& a:bank.dc_rows())for(const auto& row:a)for(auto v:row)add(v);
        const auto st=d.state();const std::array<std::int64_t,6> actual{hash,static_cast<std::int64_t>(st.symbols),st.range,st.value,st.remaining,static_cast<std::int64_t>(st.input_bits)};
        if(actual!=f.expected){std::cerr<<"fixture "<<id<<" expected:";for(auto x:f.expected)std::cerr<<' '<<x;std::cerr<<" actual:";for(auto x:actual)std::cerr<<' '<<x;std::cerr<<'\n';throw std::runtime_error("AV1 coefficient signs fixture mismatch");}
    }
    const std::array<std::uint8_t,5> g0{93,214,192,0,0};boundary(g0,15,2,15,2);
    const std::array<std::uint8_t,5> g1{182,75,96,0,0};boundary(g1,-17,1,17,4);
    const std::array<std::uint8_t,9> g2{0,0,31,160,254,5,236,0,0};boundary(g2,524301,2,63,38);
    const std::array<std::uint8_t,9> g3{124,248,16,96,242,46,38,0,0};boundary(g3,0,1,0,40);
    const std::array<std::uint8_t,9> g4{0,0,15,208,127,129,123,0,0};boundary(g4,13,2,13,40);
    const std::array<std::uint8_t,7> bad{0,0,3,244,24,0,0};
    cpv::Av1RangeDecoder d(bad,false);cpv::Av1CoeffSignCdfs bank;
    cpv::Av1CoeffContext c{0,0,4,4,{},{}};cpv::Av1CoeffLevels in{0,0,1,std::vector<std::uint8_t>(16)};in.levels[0]=15;
    reject([&]{(void)bank.read(d,c,in);});check(d.state().symbols==21);
    std::array<std::uint8_t,128> raw{};cpv::Av1RangeDecoder z(raw,false);in.levels[1]=1;
    reject([&]{(void)bank.read(z,c,in);});check(z.state().symbols==0);
    in.levels[1]=0;in.levels[0]=16;
    reject([&]{(void)bank.read(z,c,in);});check(z.state().symbols==0);
    cpv::Av1ResidualCdfs full(100);auto out=full.read(z,c,false,false,100,0,-1,0);
    check(out.eob==1&&out.tx_type==9&&out.values[0]==1&&out.neighbor.dc==2&&out.neighbor.level==1&&z.state().symbols==5);
    raw.fill(255);cpv::Av1RangeDecoder o(raw,false);cpv::Av1ResidualCdfs full2(100);out=full2.read(o,c,false,false,100,0,-1,0);
    check(out.eob==0&&out.tx_type==0&&out.neighbor.dc==0&&out.neighbor.level==0&&o.state().symbols==1);
    std::cout<<"AV1 coefficient signs: "<<std::size(cases)<<" streams, 5328 transform requests, six DC contexts, bounded Golomb and combined residual PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
