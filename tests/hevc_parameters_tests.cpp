#include "hevc_parameters.hpp"
#include <iostream>
#include <stdexcept>
namespace{
void check(bool b){if(!b)throw std::runtime_error("HEVC parameter assertion");}
}
int main(){try{
    // PTL: space=0, tier=0, idc=1, compatibility=0x60000000,
    // raw constraints=0x900000000000, level=120.
    const std::vector<std::uint8_t> raw{1,0x60,0,0,0,0x90,0,0,0,0,0,120};
    cpv::HevcBits b(raw);const auto p=cpv::read_hevc_ptl(b,1);
    check(p.general.idc==1&&p.general.compatibility==0x60000000&&p.general.constraints==0x900000000000ull&&p.level==120&&p.sub.empty()&&b.remaining()==0);
    unsigned rejected=0;
    try{cpv::HevcBits x(raw);(void)cpv::read_hevc_ptl(x,0);}catch(const std::runtime_error&){++rejected;}
    try{cpv::HevcBits x(raw);(void)cpv::read_hevc_ptl(x,2);}catch(const std::runtime_error&){++rejected;}
    try{cpv::HevcNal n;n.type=33;(void)cpv::parse_hevc_vps_prefix(n);}catch(const std::runtime_error&){++rejected;}
    try{cpv::HevcNal n;n.type=33;(void)cpv::parse_hevc_sps_prefix(n);}catch(const std::runtime_error&){++rejected;}
    check(rejected==4);std::cout<<"HEVC PTL: raw profile/compatibility/constraints, 4 invalid cases PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
