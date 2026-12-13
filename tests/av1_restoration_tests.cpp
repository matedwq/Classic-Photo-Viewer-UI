#include "av1_restoration.hpp"
#include <iostream>
namespace {
void check(bool v){if(!v)throw std::runtime_error("AV1 restoration mismatch");}
template<class F>void reject(F f){try{f();}catch(const std::runtime_error&){return;}throw std::runtime_error("AV1 restoration accepted invalid input");}
}
int main(){try{
    std::array<std::uint8_t,128> zero{},ones;ones.fill(255);
    cpv::Av1RestorationState s,t;
    cpv::Av1RangeDecoder d(zero,true),e(ones,false);
    auto u=s.read_unit(d,2,0,0,0);
    check(u.type==0&&s.counts()[0]==1&&t.counts()[0]==0);
    u=t.read_unit(e,2,0,0,0);check(u.type==1&&u.wiener==std::array<int,6>{-5,-23,-17,-5,-23,-17});
    cpv::Av1RangeDecoder chroma(ones,false);cpv::Av1RestorationState ct;
    u=ct.read_unit(chroma,2,1,0,0);check(u.type==1&&u.wiener==std::array<int,6>{0,-23,-17,0,-23,-17});
    cpv::Av1RangeDecoder sg(ones,false);
    u=t.read_unit(sg,1,2,0,0);check(u.type==2&&u.sgr_set==15&&u.sgr[0]==-96&&u.sgr[1]==95);
    cpv::Av1Sequence seq;seq.mono=1;cpv::Av1FramePrefix f;f.width=f.upscaled_width=200;f.height=200;f.mi_rows=f.mi_cols=50;
    cpv::Av1FilterHeader h;h.restoration_type[0]=2;h.restoration_size[0]=64;
    cpv::Av1RangeDecoder geo(zero,false);cpv::Av1RestorationState gs;
    auto units=cpv::read_av1_restoration(geo,gs,seq,f,h,16,16);check(units.size()==1&&units[0].row==1&&units[0].col==1);
    units=cpv::read_av1_restoration(geo,gs,seq,f,h,48,48);check(units.empty());
    reject([&]{(void)cpv::read_av1_restoration(geo,gs,seq,f,h,1,0);});
    h.restoration_size[0]=63;reject([&]{(void)cpv::read_av1_restoration(geo,gs,seq,f,h,0,0);});
    reject([&]{(void)gs.read_unit(geo,4,0,0,0);});
    std::cout<<"AV1 restoration: CDF isolation, Wiener/SGR coefficients, unit geometry and bounds PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
