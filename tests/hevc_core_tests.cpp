#include "hevc_parameter_core.hpp"
#include <iostream>
#include <stdexcept>
int main(){
    unsigned rejected=0;
    for(unsigned type:{32u,33u})for(unsigned layer:{0u,1u}){
        cpv::HevcNal n;n.type=static_cast<std::uint8_t>(type);n.layer_id=static_cast<std::uint8_t>(layer);
        try{if(type==32)(void)cpv::parse_hevc_vps(n);else (void)cpv::parse_hevc_sps_core(n);}
        catch(const std::runtime_error&){++rejected;}
    }
    if(rejected!=4)return 1;
    std::cout<<"HEVC parameter core: 4 invalid headers/empty RBSP rejected PASS\n";return 0;
}
