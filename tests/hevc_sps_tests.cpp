#include "hevc_sps.hpp"
#include <iostream>
#include <stdexcept>
int main(){
    unsigned rejects=0;
    for(auto t:{32u,33u,34u}){
        cpv::HevcNal n;n.type=static_cast<std::uint8_t>(t);
        try{(void)cpv::parse_hevc_sps(n);}catch(const std::runtime_error&){++rejects;}
    }
    cpv::HevcVui v;
    if(rejects!=3||v.video_format!=5||v.primaries!=2||v.transfer!=2||v.matrix!=2||!v.mv_over_boundaries||v.full_range)return 1;
    std::cout<<"HEVC SPS: inferred VUI defaults and 3 invalid NALs PASS\n";return 0;
}
