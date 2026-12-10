#include "hevc_pps.hpp"
#include <iostream>
#include <stdexcept>
int main(){
    cpv::HevcSpsCore s;s.prefix.width=128;s.prefix.height=96;s.prefix.ctb_log2=6;s.prefix.min_cb_log2=3;s.prefix.luma_depth=s.prefix.chroma_depth=8;
    unsigned rejects=0;
    for(unsigned t:{33u,34u})for(unsigned layer:{0u,1u}){
        cpv::HevcNal n;n.type=static_cast<std::uint8_t>(t);n.layer_id=static_cast<std::uint8_t>(layer);
        try{(void)cpv::parse_hevc_pps(n,s);}catch(const std::runtime_error&){++rejects;}
    }
    if(rejects!=4)return 1;
    std::cout<<"HEVC PPS: invalid headers and empty RBSP rejected PASS\n";return 0;
}
