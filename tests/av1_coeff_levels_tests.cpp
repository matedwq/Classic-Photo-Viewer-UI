#include "av1_coeff_levels.hpp"
#include <algorithm>
#include <iostream>
namespace {
void check(bool x){if(!x)throw std::runtime_error("AV1 coefficient level mismatch");}
template<class F>void reject(F f){try{f();}catch(const std::runtime_error&){return;}throw std::runtime_error("AV1 coefficient level accepted invalid context");}
struct Fixture{std::array<unsigned,4> args;std::array<std::int64_t,6> expected;};
constexpr Fixture cases[]={
    {{918273,0,0,0},{3312423939u,37491,43216,43215,502007,22281}},
    {{1836546,1,0,0},{1039976022u,187455,37724,0,348497,175791}},
    {{2754819,2,0,0},{2617997957u,47281,33026,17110,459886,64402}},
    {{3673092,2,1,0},{292445684u,50297,63440,22069,460992,63296}},
    {{4591365,0,0,21},{296285198u,37491,47304,47303,502412,21876}},
    {{5509638,1,0,21},{2751052299u,187455,55348,0,318538,205750}},
    {{6427911,2,0,21},{1753677402u,44877,43616,26127,464840,59448}},
    {{7346184,2,1,21},{316275004u,43228,51632,40647,466581,57707}},
    {{8264457,0,0,61},{304308137u,37491,51264,51263,503431,20857}},
    {{9182730,1,0,61},{2240942580u,187455,35027,0,267478,256810}},
    {{10101003,2,0,61},{1447516333u,42859,53776,25122,473174,51114}},
    {{11019276,2,1,61},{1494597064u,42048,40096,30699,475307,48981}},
    {{11937549,0,0,121},{4226052147u,37491,32998,32997,504194,20094}},
    {{12855822,1,0,121},{145517370u,187455,54016,0,170413,353875}},
    {{13774095,2,0,121},{1042331383u,41334,57304,41084,477151,47137}},
    {{14692368,2,1,121},{685965088u,42868,40332,29080,475045,49243}}
};
}
int main(){try{
    unsigned id=0;
    for(const auto& f:cases){
        ++id;const auto [seed,kind,adapt,q]=f.args;
        std::vector<std::uint8_t> raw(65536);std::uint32_t rng=seed,hash=2166136261u;
        for(auto& x:raw){rng=rng*1664525u+1013904223u;x=static_cast<std::uint8_t>(kind==0?0:kind==1?255:rng>>24);}
        cpv::Av1RangeDecoder d(raw,adapt!=0);cpv::Av1CoeffLevelCdfs bank(q);
        auto add=[&](unsigned v){hash=(hash^v)*16777619u;};
        for(unsigned sz=0;sz<19;++sz)for(unsigned plane=0;plane<3;++plane)for(unsigned type:{0u,10u,11u}){
            const auto g=cpv::av1_coeff_geometry(sz);
            if(type&&std::max(g.coded_width,g.coded_height)>16)continue;
            const auto scan=cpv::av1_coeff_scan(sz,type);
            for(unsigned eob:{0u,1u,g.count/8+1,g.count/4+1,g.count}){
                const auto v=bank.read(d,sz,type,plane,eob);
                check(v.tx_size==sz&&v.tx_type==type&&v.eob==eob&&v.levels.size()==g.count);
                if(eob)check(v.levels[scan[eob-1]]>0);
                for(unsigned i=eob;i<g.count;++i)check(!v.levels[scan[i]]);
                add(sz);add(type);add(eob);for(auto x:v.levels){check(x<=15);add(x);}
            }
        }
        auto group=[&](const auto& g){for(const auto& x:g)for(const auto& y:x)for(const auto& row:y)for(auto v:row)add(v);};
        group(bank.eob_rows());group(bank.base_rows());group(bank.br_rows());
        const auto st=d.state();const std::array<std::int64_t,6> actual{hash,static_cast<std::int64_t>(st.symbols),st.range,st.value,st.remaining,static_cast<std::int64_t>(st.input_bits)};
        if(actual!=f.expected){std::cerr<<"fixture "<<id<<" expected:";for(auto x:f.expected)std::cerr<<' '<<x;std::cerr<<" actual:";for(auto x:actual)std::cerr<<' '<<x;std::cerr<<'\n';throw std::runtime_error("AV1 coefficient levels fixture mismatch");}
    }
    std::array<std::uint8_t,16> a{};a[1]=15;a[4]=15;a[5]=15;
    check(cpv::av1_coeff_base_context(0,0,a,0)==0);
    check(cpv::av1_coeff_base_context(0,10,a,0)==29);
    check(cpv::av1_coeff_br_context(0,0,a,0)==6);
    check(cpv::av1_coeff_eob_context(0,0)==0&&cpv::av1_coeff_eob_context(0,2)==1&&cpv::av1_coeff_eob_context(0,4)==2&&cpv::av1_coeff_eob_context(0,5)==3);
    reject([&]{(void)cpv::av1_coeff_base_context(0,0,a,16);});
    reject([&]{(void)cpv::av1_coeff_eob_context(0,16);});
    reject([]{cpv::Av1CoeffLevelCdfs bad(256);});
    std::array<std::uint8_t,128> raw{};cpv::Av1RangeDecoder d(raw,false);cpv::Av1CoeffLevelCdfs bank(100);
    auto v=bank.read(d,0,0,0,0);check(d.state().symbols==0&&v.levels[0]==0);
    reject([&]{(void)bank.read(d,0,0,0,17);});check(d.state().symbols==0);
    raw.fill(255);cpv::Av1RangeDecoder e(raw,false);v=bank.read(e,0,0,0,1);check(v.levels[0]==15&&e.state().symbols==5);
    std::cout<<"AV1 coefficient levels: "<<std::size(cases)<<" streams, 8880 transform requests, base/EOB/BR and exact state PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
