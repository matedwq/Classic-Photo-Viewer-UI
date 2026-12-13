#include "av1_quantization.hpp"
#include "av1_obu.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
int main(int argc,char** argv){try{
    if(argc!=2)throw std::runtime_error("usage: av1_quantization_probe ITEM_OBU");
    std::ifstream f(std::filesystem::path(argv[1]),std::ios::binary|std::ios::ate);
    if(!f)throw std::runtime_error("input open");
    const auto n=f.tellg();
    if(n<=0||n>std::streamoff(256u*1024u*1024u))throw std::runtime_error("input bounds");
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(n));f.seekg(0);
    if(!f.read(reinterpret_cast<char*>(bytes.data()),static_cast<std::streamsize>(bytes.size())))throw std::runtime_error("input read");
    const auto obus=cpv::parse_av1_obus(bytes);
    const cpv::Av1Obu* seq=nullptr;const cpv::Av1Obu* frame=nullptr;
    for(const auto& o:obus){
        if(o.type==1){if(seq||frame)throw std::runtime_error("sequence ordering");seq=&o;}
        if(o.type==3||o.type==6){if(!seq||frame)throw std::runtime_error("frame ordering");frame=&o;}
    }
    if(!seq||!frame)throw std::runtime_error("missing sequence/frame");
    if(frame->temporal_id||frame->spatial_id)throw cpv::Av1FrameUnsupported("AV1 layer selection deferred");
    const auto data=std::span<const std::uint8_t>(bytes);
    const auto s=cpv::parse_av1_sequence(data.subspan(seq->payload_offset,seq->payload_size));
    const auto a=cpv::parse_av1_frame_prefix(data.subspan(frame->payload_offset,frame->payload_size),s);
    const auto t=cpv::parse_av1_tile_layout(data.subspan(frame->payload_offset,frame->payload_size),s,a);
    const auto q=cpv::parse_av1_quantization(data.subspan(frame->payload_offset,frame->payload_size),s,a,t);
    std::cout<<"{\"base_q\":"<<q.base_q<<",\"diff_uv\":"<<q.diff_uv<<",\"using_qmatrix\":"<<q.using_qmatrix<<",\"qm_y\":"<<q.qm_y<<",\"qm_u\":"<<q.qm_u<<",\"qm_v\":"<<q.qm_v<<",\"y_dc\":"<<q.y_dc<<",\"u_dc\":"<<q.u_dc<<",\"u_ac\":"<<q.u_ac<<",\"v_dc\":"<<q.v_dc<<",\"v_ac\":"<<q.v_ac<<",\"segmentation\":"<<q.segmentation<<",\"update_map\":"<<q.update_map<<",\"temporal_update\":"<<q.temporal_update<<",\"update_data\":"<<q.update_data<<",\"pre_skip\":"<<q.pre_skip<<",\"last_active\":"<<q.last_active<<",\"delta_q_present\":"<<q.delta_q_present<<",\"delta_q_res\":"<<q.delta_q_res<<",\"delta_lf_present\":"<<q.delta_lf_present<<",\"delta_lf_res\":"<<q.delta_lf_res<<",\"delta_lf_multi\":"<<q.delta_lf_multi<<",\"coded_lossless\":"<<q.coded_lossless<<",\"all_lossless\":"<<q.all_lossless<<",\"filter_bit_offset\":"<<q.filter_bit_offset;
    std::cout<<",\"feature_enabled\":[";
    for(std::size_t i=0;i<q.feature_enabled.size();++i){if(i)std::cout<<',';std::cout<<q.feature_enabled[i];}
    std::cout<<']';
    std::cout<<",\"feature_data\":[";
    for(std::size_t i=0;i<q.feature_data.size();++i){if(i)std::cout<<',';std::cout<<q.feature_data[i];}
    std::cout<<']';
    std::cout<<",\"segment_q\":[";
    for(std::size_t i=0;i<q.segment_q.size();++i){if(i)std::cout<<',';std::cout<<q.segment_q[i];}
    std::cout<<']';
    std::cout<<",\"lossless\":[";
    for(std::size_t i=0;i<q.lossless.size();++i){if(i)std::cout<<',';std::cout<<q.lossless[i];}
    std::cout<<']';
    std::cout<<"}\n";
    return 0;
}catch(const cpv::Av1FrameUnsupported& e){std::cerr<<e.what()<<'\n';return 3;}
catch(const cpv::Av1SequenceUnsupported& e){std::cerr<<e.what()<<'\n';return 3;}
catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 2;}}
