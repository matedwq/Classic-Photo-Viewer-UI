#include "hevc_parameters.hpp"
#include <fstream>
#include <iostream>
#include <stdexcept>
namespace{
void profile(const cpv::HevcProfile& p){std::cout<<' '<<p.space<<' '<<p.tier<<' '<<p.idc<<' '<<p.compatibility<<' '<<p.constraints;}
void ptl(const cpv::HevcPtl& p){
    profile(p.general);std::cout<<' '<<p.level<<' '<<p.sub.size();
    for(const auto& s:p.sub){std::cout<<' '<<bool(s.profile)<<' '<<bool(s.level);if(s.profile)profile(*s.profile);if(s.level)std::cout<<' '<<*s.level;}
}
void order(const std::vector<cpv::HevcOrdering>& v){
    std::cout<<' '<<v.size();for(const auto& x:v)std::cout<<' '<<x.buffering_minus1<<' '<<x.reorder<<' '<<x.latency_plus1;
}
}
int main(int argc,char** argv){try{
    if(argc!=3)throw std::runtime_error("usage: hevc_parameters_probe 32|33 rbsp");
    std::ifstream in(argv[2],std::ios::binary|std::ios::ate);
    if(!in)throw std::runtime_error("open");const auto len=in.tellg();
    if(len<0||len>std::streamoff(64u*1024u*1024u))throw std::runtime_error("size");
    cpv::HevcNal n;n.type=static_cast<std::uint8_t>(std::stoi(argv[1]));
    n.rbsp.resize(static_cast<std::size_t>(len));in.seekg(0);
    if(!n.rbsp.empty()&&!in.read(reinterpret_cast<char*>(n.rbsp.data()),static_cast<std::streamsize>(n.rbsp.size())))throw std::runtime_error("read");
    if(n.type==32){
        auto v=cpv::parse_hevc_vps_prefix(n);
        std::cout<<32<<' '<<v.id<<' '<<v.layers<<' '<<v.sublayers<<' '<<v.base_internal<<' '<<v.base_available<<' '<<v.nested<<' '<<v.consumed_bits;
        ptl(v.ptl);order(v.ordering);
    }else if(n.type==33){
        auto s=cpv::parse_hevc_sps_prefix(n);
        std::cout<<33<<' '<<s.vps_id<<' '<<s.sublayers<<' '<<s.nested<<' '<<s.id<<' '<<s.chroma<<' '<<s.separate_plane<<' '<<s.width<<' '<<s.height<<' '<<s.left<<' '<<s.right<<' '<<s.top<<' '<<s.bottom<<' '<<s.display_width<<' '<<s.display_height<<' '<<s.luma_depth<<' '<<s.chroma_depth<<' '<<s.poc_bits<<' '<<s.min_cb_log2<<' '<<s.ctb_log2<<' '<<s.min_tb_log2<<' '<<s.max_tb_log2<<' '<<s.inter_depth<<' '<<s.intra_depth<<' '<<s.consumed_bits;
        ptl(s.ptl);order(s.ordering);
    }else throw std::runtime_error("parameter type");
    std::cout<<'\n';return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
