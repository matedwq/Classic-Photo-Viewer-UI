#include "hevc_ctu.hpp"
#include <array>
#include <iostream>
#include <stdexcept>
int main(){try{
    using namespace cpv;
    const std::array<std::uint8_t,4> z{};
    auto c=init_hevc_intra_contexts(22);
    auto d=init_hevc_cabac(139,22);
    if(c.split[0].state!=d.state||c.split[0].mps!=d.mps)return 1;
    HevcCabac a(z);
    auto x=read_hevc_first_ctu(a,c,{64,64,3,6,1,8,8,false,false});
    if(!x.root_split_coded||x.root_split!=d.mps)return 1;
    HevcCabac b(z);
    x=read_hevc_first_ctu(b,c,{32,64,3,6,1,8,8,false,false});
    if(x.root_split_coded||!x.root_split||b.bits_read()!=9)return 1;
    HevcCabac e(z);
    x=read_hevc_first_ctu(e,c,{8,8,3,3,0,10,10,false,false});
    if(x.root_split_coded||x.root_split||e.bits_read()!=9)return 1;
    try{(void)read_hevc_first_ctu(e,c,{8,8,3,7,0,8,8,false,false});return 1;}
    catch(const std::runtime_error&){}
    std::cout<<"HEVC first CTU root bounds and context smoke PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
