#include "hevc_slice.hpp"
#include <fstream>
#include <iostream>
#include <stdexcept>
std::vector<std::uint8_t> load(const char* path){
    std::ifstream in(path,std::ios::binary|std::ios::ate);if(!in)throw std::runtime_error("open");
    auto n=in.tellg();if(n<0||n>std::streamoff(64u*1024u*1024u))throw std::runtime_error("size");
    std::vector<std::uint8_t> b(static_cast<std::size_t>(n));in.seekg(0);
    if(!b.empty()&&!in.read(reinterpret_cast<char*>(b.data()),static_cast<std::streamsize>(b.size())))throw std::runtime_error("read");return b;
}
int main(int argc,char** argv){try{
    if(argc!=4)throw std::runtime_error("usage: hevc_slice_probe sps.rbsp pps.rbsp slice.nal");
    cpv::HevcNal sn;sn.type=33;sn.rbsp=load(argv[1]);cpv::HevcNal pn;pn.type=34;pn.rbsp=load(argv[2]);
    auto s=cpv::parse_hevc_sps(sn);auto p=cpv::parse_hevc_pps(pn,s.core);
    auto h=cpv::parse_hevc_idr_slice(cpv::decode_hevc_nal(load(argv[3])),s.core,p);
    std::cout<<h.first<<' '<<h.no_output_prior<<' '<<h.pps_id<<' '<<h.address<<' '<<h.type<<' '<<h.output<<' '<<h.colour_plane<<' '<<h.sao_luma<<' '<<h.sao_chroma<<' '<<h.qp_delta<<' '<<h.qp<<' '<<h.cb_delta<<' '<<h.cr_delta<<' '<<h.cu_chroma_qp<<' '<<h.deblock_override<<' '<<h.deblock_disabled<<' '<<h.beta_div2<<' '<<h.tc_div2<<' '<<h.across_slices<<' '<<h.entry_width<<' '<<h.entry_sizes_ebsp.size();
    for(auto v:h.entry_sizes_ebsp)std::cout<<' '<<v;
    std::cout<<' '<<h.extension.size();for(auto v:h.extension)std::cout<<' '<<unsigned(v);
    std::cout<<' '<<h.data_rbsp_offset<<' '<<h.data_ebsp_offset<<'\n';return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
