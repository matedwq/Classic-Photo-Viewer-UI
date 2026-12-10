#include "hevc_levels.hpp"
#include <iostream>
#include <stdexcept>
int main(){try{
    using namespace cpv;
    std::array<std::uint8_t,4> z{};
    HevcCabac a(z);auto c=init_hevc_level_contexts(22);HevcLevelState st;
    HevcSignificantGroup g;g.present=true;
    auto r=read_hevc_group_levels(a,c,st,g,0,true);
    if(!r.levels.empty()||a.bits_read()!=9||st.greater1_state!=1)return 1;
    if(read_hevc_level_remaining(a,0)!=0)return 1;
    try{(void)read_hevc_level_remaining(a,5);return 1;}catch(const std::runtime_error&){}
    g.ranks={2,2};
    try{(void)read_hevc_group_levels(a,c,st,g,0,false);return 1;}catch(const std::runtime_error&){}
    std::cout<<"HEVC levels empty group and bounded Rice PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
