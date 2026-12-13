#include "av1_tile_layout.hpp"
#include "av1_obu.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
int main(int argc,char** argv){try{
    if(argc!=2)throw std::runtime_error("usage: av1_tile_layout_probe ITEM_OBU");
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
    std::cout<<"{\"uniform\":"<<t.uniform<<",\"sb_cols\":"<<t.sb_cols<<",\"sb_rows\":"<<t.sb_rows
        <<",\"cols_log2\":"<<t.cols_log2<<",\"rows_log2\":"<<t.rows_log2<<",\"context_id\":"<<t.context_id
        <<",\"size_bytes\":"<<t.size_bytes<<",\"quant_bit_offset\":"<<t.quant_bit_offset<<",\"col_starts\":[";
    for(std::size_t i=0;i<t.col_starts.size();++i){if(i)std::cout<<',';std::cout<<t.col_starts[i];}
    std::cout<<"],\"row_starts\":[";
    for(std::size_t i=0;i<t.row_starts.size();++i){if(i)std::cout<<',';std::cout<<t.row_starts[i];}
    std::cout<<"]}\n";
    return 0;
}catch(const cpv::Av1FrameUnsupported& e){std::cerr<<e.what()<<'\n';return 3;}
catch(const cpv::Av1SequenceUnsupported& e){std::cerr<<e.what()<<'\n';return 3;}
catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 2;}}
