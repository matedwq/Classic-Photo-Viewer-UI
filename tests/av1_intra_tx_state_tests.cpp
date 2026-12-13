#include "av1_first_tx_size.hpp"
#include <iostream>
namespace {
struct Fixture{std::array<unsigned,3> args;std::array<std::int64_t,6> expected;};
constexpr Fixture cases[]={
    {{918273,0,0},{556165149u,315,59216,59215,32320,448}},
    {{1836546,1,1},{3047617898u,315,36330,0,32544,224}},
    {{2754819,2,0},{93998409u,315,61504,31187,32344,424}},
    {{3673092,2,1},{768014275u,315,36346,16248,32389,379}},
    {{4591365,0,0},{556165149u,315,59216,59215,32320,448}},
    {{5509638,1,1},{3047617898u,315,36330,0,32544,224}},
    {{6427911,2,0},{2756880283u,315,47440,32349,32335,433}},
    {{7346184,2,1},{1120241130u,315,38812,14796,32405,363}},
    {{8264457,0,0},{556165149u,315,59216,59215,32320,448}},
    {{9182730,1,1},{3047617898u,315,36330,0,32544,224}},
    {{10101003,2,0},{3248596209u,315,40192,31078,32372,396}},
    {{11019276,2,1},{1999086911u,315,63688,32482,32384,384}}
};
constexpr unsigned blocks[22][4]={{1,1,0,0},{1,2,5,1},{2,1,6,1},{2,2,1,1},{2,4,7,2},{4,2,8,2},{4,4,2,2},{4,8,9,3},{8,4,10,3},{8,8,3,3},{8,16,11,4},{16,8,12,4},{16,16,4,4},{16,32,4,4},{32,16,4,4},{32,32,4,4},{1,4,13,2},{4,1,14,2},{2,8,15,3},{8,2,16,3},{4,16,17,4},{16,4,18,4}};
constexpr unsigned dims[19][2]={{4,4},{8,8},{16,16},{32,32},{64,64},{4,8},{8,4},{8,16},{16,8},{16,32},{32,16},{32,64},{64,32},{4,16},{16,4},{8,32},{32,8},{16,64},{64,16}};
void check(bool v){if(!v)throw std::runtime_error("AV1 intra TX context assertion");}
}
int main(){try{
    unsigned id=0;
    for(const auto& f:cases){
        ++id;const auto [seed,kind,adapt]=f.args;
        std::vector<std::uint8_t> bytes(4096);std::uint32_t rng=seed,hash=2166136261u;
        for(auto& x:bytes){rng=rng*1664525u+1013904223u;x=static_cast<std::uint8_t>(kind==0?0:kind==1?255:rng>>24);}
        cpv::Av1RangeDecoder d(bytes,adapt!=0);cpv::Av1IntraTxCdfs bank;
        auto add=[&](std::uint32_t v){hash=(hash^v)*16777619u;};
        for(unsigned rep=0;rep<8;++rep)for(const auto& v:blocks)for(unsigned ctx=0;ctx<3;++ctx){
            cpv::Av1FirstBlock b;b.mi_width=v[0];b.mi_height=v[1];b.lossless=rep==6;b.skip=rep%2;
            cpv::Av1FilterHeader h;h.tx_mode=b.lossless?0:rep==5?1:2;
            cpv::Av1PaletteMaps maps;maps.deferred_intrabc=rep==7;
            unsigned aw=0,lh=0;
            if(ctx==1){if(rep%2)aw=dims[v[2]][0];else lh=dims[v[2]][1];}
            if(ctx==2){aw=rep%2?128:dims[v[2]][0];lh=rep%2?128:dims[v[2]][1];}
            if(ctx==0&&rep%2){aw=dims[v[2]][0]>4?dims[v[2]][0]/2:0;lh=dims[v[2]][1]>4?dims[v[2]][1]/2:0;}
            const auto t=cpv::read_av1_intra_tx_size(d,bank,b,h,maps,aw,lh);
            add(t.deferred_intrabc);add(t.size);add(t.width);add(t.height);add(t.depth);add(t.coded_depth);
        }
        for(const auto& row:bank.tx8)for(auto v:row)add(v);
        for(const auto& group:bank.tx_large)for(const auto& row:group)for(auto v:row)add(v);
        const auto st=d.state();const std::array<std::int64_t,6> actual{hash,static_cast<std::int64_t>(st.symbols),st.range,st.value,st.remaining,static_cast<std::int64_t>(st.input_bits)};
        if(actual!=f.expected){std::cerr<<"fixture "<<id<<" expected:";for(auto x:f.expected)std::cerr<<' '<<x;std::cerr<<" actual:";for(auto x:actual)std::cerr<<' '<<x;std::cerr<<'\n';throw std::runtime_error("AV1 intra TX persistent fixture mismatch");}
    }
    std::array<std::uint8_t,32> z{};cpv::Av1RangeDecoder d(z,true);cpv::Av1IntraTxCdfs bank;
    cpv::Av1FirstBlock b;b.mi_width=b.mi_height=2;cpv::Av1FilterHeader h;h.tx_mode=2;cpv::Av1PaletteMaps m;
    auto t=cpv::read_av1_intra_tx_size(d,bank,b,h,m,8,8);
    check(t.size==1&&bank.tx8[2][0]==24848&&bank.tx8[2][2]==1&&bank.tx8[0][2]==0&&bank.tx8[1][2]==0);
    bool bad=false;try{(void)cpv::read_av1_intra_tx_size(d,bank,b,h,m,7,8);}catch(const std::runtime_error&){bad=true;}check(bad&&d.state().symbols==1);
    std::cout<<"AV1 intra TX state: "<<std::size(cases)<<" fixtures, 6336 block requests, all 12 depth contexts and persistent CDF PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
