#include "av1_first_tx_size.hpp"
#include <iostream>
namespace {void check(bool v){if(!v)throw std::runtime_error("AV1 first TX size mismatch");}}
int main(){try{
    std::array<std::uint8_t,32> zero{},ones;ones.fill(255);
    cpv::Av1FilterHeader f;cpv::Av1FirstBlock b;cpv::Av1PaletteMaps m;
    constexpr unsigned cases[][5]={{1,1,0,0,0},{1,2,5,0,1},{2,1,6,0,1},{2,2,1,0,1},{2,4,7,0,2},{4,2,8,0,2},{4,4,2,0,2},{4,8,9,1,2},{8,4,10,1,2},{8,8,3,1,2},{8,16,11,2,2},{16,8,12,2,2},{16,16,4,2,2},{16,32,4,2,2},{32,16,4,2,2},{32,32,4,2,2},{1,4,13,0,2},{4,1,14,0,2},{2,8,15,1,2},{8,2,16,1,2},{4,16,17,2,2},{16,4,18,2,2}};
    for(const auto& v:cases){
        b.mi_width=v[0];b.mi_height=v[1];
        f.tx_mode=1;cpv::Av1RangeDecoder a(zero,false);
        auto t=cpv::read_av1_first_tx_size(a,b,f,m);
        check(t.size==v[2]&&!t.coded_depth&&a.state().symbols==0);
        f.tx_mode=2;
        for(unsigned skip:{0u,1u}){
            b.skip=skip;cpv::Av1RangeDecoder d(zero,true),e(ones,false);
            t=cpv::read_av1_first_tx_size(d,b,f,m);
            check(t.size==v[2]&&t.depth==0&&t.coded_depth==unsigned(v[4]>0)&&d.state().symbols==t.coded_depth);
            t=cpv::read_av1_first_tx_size(e,b,f,m);
            check(t.size==v[3]&&t.depth==v[4]&&e.state().symbols==t.coded_depth);
        }
        b.lossless=1;f.tx_mode=0;cpv::Av1RangeDecoder d(zero,false);
        t=cpv::read_av1_first_tx_size(d,b,f,m);check(t.size==0&&t.width==4&&t.height==4&&d.state().symbols==0);
        b.lossless=0;
    }
    b.mi_width=b.mi_height=2;f.tx_mode=2;m.deferred_intrabc=true;cpv::Av1RangeDecoder d(zero,false);
    check(cpv::read_av1_first_tx_size(d,b,f,m).deferred_intrabc&&d.state().symbols==0);
    m.deferred_intrabc=false;b.mi_width=3;bool bad=false;
    try{(void)cpv::read_av1_first_tx_size(d,b,f,m);}catch(const std::runtime_error&){bad=true;}check(bad);
    b.mi_width=2;f.tx_mode=0;bad=false;
    try{(void)cpv::read_av1_first_tx_size(d,b,f,m);}catch(const std::runtime_error&){bad=true;}check(bad);
    std::cout<<"AV1 first TX size: 22 blocks, lossless, largest, select, skipped intra and bounds PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
