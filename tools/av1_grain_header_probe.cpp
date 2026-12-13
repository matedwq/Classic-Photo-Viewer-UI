#include "av1_grain_header.hpp"
#include "av1_obu.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
int main(int argc,char** argv){try{
    if(argc!=2)throw std::runtime_error("usage: av1_grain_header_probe ITEM_OBU");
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
    const auto fheader=cpv::parse_av1_filter_header(data.subspan(frame->payload_offset,frame->payload_size),s,a,q);
    const auto g=cpv::parse_av1_grain_header(data.subspan(frame->payload_offset,frame->payload_size),s,a,fheader,frame->type);
    std::cout<<"{\"apply\":"<<g.apply<<",\"seed\":"<<g.seed<<",\"chroma_from_luma\":"<<g.chroma_from_luma<<",\"scaling_minus8\":"<<g.scaling_minus8<<",\"lag\":"<<g.lag<<",\"coeff_shift_minus6\":"<<g.coeff_shift_minus6<<",\"scale_shift\":"<<g.scale_shift<<",\"cb_mult\":"<<g.cb_mult<<",\"cb_luma_mult\":"<<g.cb_luma_mult<<",\"cb_offset\":"<<g.cb_offset<<",\"cr_mult\":"<<g.cr_mult<<",\"cr_luma_mult\":"<<g.cr_luma_mult<<",\"cr_offset\":"<<g.cr_offset<<",\"overlap\":"<<g.overlap<<",\"clip\":"<<g.clip<<",\"syntax_end_bit\":"<<g.syntax_end_bit<<",\"header_bytes\":"<<g.header_bytes;
    std::cout<<",\"y_values\":[";
    for(std::size_t i=0;i<g.y_values.size();++i){if(i)std::cout<<',';std::cout<<g.y_values[i];}
    std::cout<<']';
    std::cout<<",\"y_scaling\":[";
    for(std::size_t i=0;i<g.y_scaling.size();++i){if(i)std::cout<<',';std::cout<<g.y_scaling[i];}
    std::cout<<']';
    std::cout<<",\"cb_values\":[";
    for(std::size_t i=0;i<g.cb_values.size();++i){if(i)std::cout<<',';std::cout<<g.cb_values[i];}
    std::cout<<']';
    std::cout<<",\"cb_scaling\":[";
    for(std::size_t i=0;i<g.cb_scaling.size();++i){if(i)std::cout<<',';std::cout<<g.cb_scaling[i];}
    std::cout<<']';
    std::cout<<",\"cr_values\":[";
    for(std::size_t i=0;i<g.cr_values.size();++i){if(i)std::cout<<',';std::cout<<g.cr_values[i];}
    std::cout<<']';
    std::cout<<",\"cr_scaling\":[";
    for(std::size_t i=0;i<g.cr_scaling.size();++i){if(i)std::cout<<',';std::cout<<g.cr_scaling[i];}
    std::cout<<']';
    std::cout<<",\"ar_y\":[";
    for(std::size_t i=0;i<g.ar_y.size();++i){if(i)std::cout<<',';std::cout<<g.ar_y[i];}
    std::cout<<']';
    std::cout<<",\"ar_cb\":[";
    for(std::size_t i=0;i<g.ar_cb.size();++i){if(i)std::cout<<',';std::cout<<g.ar_cb[i];}
    std::cout<<']';
    std::cout<<",\"ar_cr\":[";
    for(std::size_t i=0;i<g.ar_cr.size();++i){if(i)std::cout<<',';std::cout<<g.ar_cr[i];}
    std::cout<<']';
    std::cout<<"}\n";
    return 0;
}catch(const cpv::Av1FrameUnsupported& e){std::cerr<<e.what()<<'\n';return 3;}
catch(const cpv::Av1SequenceUnsupported& e){std::cerr<<e.what()<<'\n';return 3;}
catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 2;}}
