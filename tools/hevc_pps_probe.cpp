#include "hevc_pps.hpp"
#include <fstream>
#include <iostream>
#include <stdexcept>
cpv::HevcNal load(const char* path,unsigned type){
    std::ifstream in(path,std::ios::binary|std::ios::ate);if(!in)throw std::runtime_error("open");
    const auto n=in.tellg();if(n<0||n>std::streamoff(64u*1024u*1024u))throw std::runtime_error("size");
    cpv::HevcNal nal;nal.type=static_cast<std::uint8_t>(type);nal.rbsp.resize(static_cast<std::size_t>(n));in.seekg(0);
    if(!nal.rbsp.empty()&&!in.read(reinterpret_cast<char*>(nal.rbsp.data()),static_cast<std::streamsize>(nal.rbsp.size())))throw std::runtime_error("read");
    return nal;
}
int main(int argc,char** argv){try{
    if(argc!=3)throw std::runtime_error("usage: hevc_pps_probe sps.rbsp pps.rbsp");
    const auto s=cpv::parse_hevc_sps(load(argv[1],33));
    const auto p=cpv::parse_hevc_pps(load(argv[2],34),s.core);
    std::cout<<p.id<<' '<<p.sps_id<<' '<<p.dependent<<' '<<p.output_present<<' '<<p.extra_header_bits<<' '<<p.sign_hiding<<' '<<p.cabac_init<<' '<<p.ref_l0_minus1<<' '<<p.ref_l1_minus1<<' '<<p.init_qp_minus26<<' '<<p.constrained_intra<<' '<<p.transform_skip<<' '<<p.cu_qp_delta<<' '<<p.qp_delta_depth<<' '<<p.cb_offset<<' '<<p.cr_offset<<' '<<p.slice_chroma_offsets<<' '<<p.weighted_pred<<' '<<p.weighted_bipred<<' '<<p.transquant_bypass<<' '<<p.tiles<<' '<<p.wpp<<' '<<p.uniform;
    for(const auto& a:{p.columns,p.rows}){std::cout<<' '<<a.size();for(auto v:a)std::cout<<' '<<v;}
    std::cout<<' '<<p.across_tiles<<' '<<p.across_slices<<' '<<p.deblock_control<<' '<<p.deblock_override<<' '<<p.deblock_disabled<<' '<<p.beta_div2<<' '<<p.tc_div2<<' '<<p.scaling_present<<' '<<p.scaling.size();
    for(const auto& x:p.scaling){std::cout<<' '<<x.size_id<<' '<<x.matrix_id<<' '<<x.explicit_mode<<' '<<x.pred_delta<<' '<<x.dc_minus8<<' '<<x.deltas.size();for(auto d:x.deltas)std::cout<<' '<<d;}
    std::cout<<' '<<p.lists_modification<<' '<<p.parallel_merge_log2<<' '<<p.slice_header_extension<<' '<<p.extension_present<<' '<<p.range_extension<<' '<<p.transform_skip_log2<<' '<<p.cross_component<<' '<<p.chroma_qp_list<<' '<<p.chroma_qp_depth<<' '<<p.chroma_offsets.size();
    for(const auto& a:p.chroma_offsets)std::cout<<' '<<a[0]<<' '<<a[1];
    std::cout<<' '<<p.sao_luma_scale<<' '<<p.sao_chroma_scale<<'\n';return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
