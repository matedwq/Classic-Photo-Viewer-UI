#include "av1_filter_header.hpp"
#include "av1_obu.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
int main(int argc,char** argv){try{
    if(argc!=2)throw std::runtime_error("usage: av1_filter_header_probe ITEM_OBU");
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
    std::cout<<"{\"sharpness\":"<<fheader.sharpness<<",\"delta_enabled\":"<<fheader.delta_enabled<<",\"delta_update\":"<<fheader.delta_update<<",\"cdef_damping\":"<<fheader.cdef_damping<<",\"cdef_bits\":"<<fheader.cdef_bits<<",\"restoration_shift\":"<<fheader.restoration_shift<<",\"restoration_uv_shift\":"<<fheader.restoration_uv_shift<<",\"tx_mode\":"<<fheader.tx_mode<<",\"reduced_tx_set\":"<<fheader.reduced_tx_set<<",\"grain_bit_offset\":"<<fheader.grain_bit_offset;
    std::cout<<",\"levels\":[";
    for(std::size_t i=0;i<fheader.levels.size();++i){if(i)std::cout<<',';std::cout<<fheader.levels[i];}
    std::cout<<']';
    std::cout<<",\"ref_update\":[";
    for(std::size_t i=0;i<fheader.ref_update.size();++i){if(i)std::cout<<',';std::cout<<fheader.ref_update[i];}
    std::cout<<']';
    std::cout<<",\"ref_delta\":[";
    for(std::size_t i=0;i<fheader.ref_delta.size();++i){if(i)std::cout<<',';std::cout<<fheader.ref_delta[i];}
    std::cout<<']';
    std::cout<<",\"mode_update\":[";
    for(std::size_t i=0;i<fheader.mode_update.size();++i){if(i)std::cout<<',';std::cout<<fheader.mode_update[i];}
    std::cout<<']';
    std::cout<<",\"mode_delta\":[";
    for(std::size_t i=0;i<fheader.mode_delta.size();++i){if(i)std::cout<<',';std::cout<<fheader.mode_delta[i];}
    std::cout<<']';
    std::cout<<",\"cdef_y_primary\":[";
    for(std::size_t i=0;i<fheader.cdef_y_primary.size();++i){if(i)std::cout<<',';std::cout<<fheader.cdef_y_primary[i];}
    std::cout<<']';
    std::cout<<",\"cdef_y_secondary\":[";
    for(std::size_t i=0;i<fheader.cdef_y_secondary.size();++i){if(i)std::cout<<',';std::cout<<fheader.cdef_y_secondary[i];}
    std::cout<<']';
    std::cout<<",\"cdef_uv_primary\":[";
    for(std::size_t i=0;i<fheader.cdef_uv_primary.size();++i){if(i)std::cout<<',';std::cout<<fheader.cdef_uv_primary[i];}
    std::cout<<']';
    std::cout<<",\"cdef_uv_secondary\":[";
    for(std::size_t i=0;i<fheader.cdef_uv_secondary.size();++i){if(i)std::cout<<',';std::cout<<fheader.cdef_uv_secondary[i];}
    std::cout<<']';
    std::cout<<",\"restoration_type\":[";
    for(std::size_t i=0;i<fheader.restoration_type.size();++i){if(i)std::cout<<',';std::cout<<fheader.restoration_type[i];}
    std::cout<<']';
    std::cout<<",\"restoration_size\":[";
    for(std::size_t i=0;i<fheader.restoration_size.size();++i){if(i)std::cout<<',';std::cout<<fheader.restoration_size[i];}
    std::cout<<']';
    std::cout<<"}\n";
    return 0;
}catch(const cpv::Av1FrameUnsupported& e){std::cerr<<e.what()<<'\n';return 3;}
catch(const cpv::Av1SequenceUnsupported& e){std::cerr<<e.what()<<'\n';return 3;}
catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 2;}}
