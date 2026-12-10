#include "hevc_cabac.hpp"
#include <array>
#include <iostream>
#include <stdexcept>
int main(){try{
    using namespace cpv;
    const std::array<std::uint8_t,2> zero{0,0},end{254,128},bad{255,0};
    const std::array<std::uint8_t,1> short_data{0};
    auto c=init_hevc_cabac(154,22);
    if(c.state!=0||!c.mps)return 1;
    c=init_hevc_cabac(0,51);if(c.state!=62||c.mps)return 1;
    c=init_hevc_cabac(255,51);if(c.state!=62||!c.mps)return 1;
    HevcCabac a(zero);c={0,false};
    if(a.regular(c)||c.state!=1||c.mps||a.range()!=270||a.bits_read()!=9)return 1;
    if(a.bypass()||a.terminate()||a.bits_read()!=10||a.range()!=268)return 1;
    HevcCabac z(end);if(!z.terminate()||!z.finished()||z.bits_read()!=9)return 1;
    unsigned rejected=0;
    auto reject=[&](auto fun){try{fun();}catch(const std::runtime_error&){++rejected;}};
    reject([&]{HevcCabac d(bad);});reject([&]{HevcCabac d(short_data);});
    reject([&]{(void)z.bypass();});reject([&]{(void)init_hevc_cabac(256,0);});
    reject([&]{HevcCabacContext q{64,false};(void)a.regular(q);});
    reject([&]{for(int i=0;i<20;++i)(void)a.bypass();});
    reject([&]{(void)a.terminate();});
    if(rejected!=7)return 1;
    std::cout<<"HEVC CABAC arithmetic smoke and bounds PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
