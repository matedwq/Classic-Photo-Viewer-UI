#include "hevc_slice.hpp"
#include <iostream>
#include <stdexcept>
int main(){try{
    cpv::HevcSpsCore s;s.prefix.width=64;s.prefix.height=64;s.prefix.ctb_log2=6;s.prefix.luma_depth=8;
    cpv::HevcPps p;p.columns={1};p.rows={1};
    // first=1, no_output=0, PPS ue(0)=1, type ue(2)=011, QP se(0)=1, alignment=1
    auto n=cpv::decode_hevc_nal(std::vector<std::uint8_t>{0x26,1,0xaf,0x80});
    auto h=cpv::parse_hevc_idr_slice(n,s,p);
    if(!h.first||h.type!=2||h.qp!=26||h.data_rbsp_offset!=1||h.data_ebsp_offset!=1)return 1;
    unsigned rejected=0;
    for(unsigned t:{1u,21u,33u}){n.type=static_cast<std::uint8_t>(t);try{(void)cpv::parse_hevc_idr_slice(n,s,p);}catch(const std::runtime_error&){++rejected;}}
    if(rejected!=3)return 1;
    std::cout<<"HEVC IDR slice: exact alignment and QP, 3 unsupported NAL types rejected PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
