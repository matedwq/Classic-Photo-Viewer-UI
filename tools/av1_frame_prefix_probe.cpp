#include "av1_frame_prefix.hpp"
#include "av1_obu.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
int main(int argc,char** argv){try{
    if(argc!=2)throw std::runtime_error("usage: av1_frame_prefix_probe ITEM_OBU");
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
    std::cout<<"{\"show_existing\":"<<a.show_existing<<",\"frame_type\":"<<a.frame_type<<",\"show_frame\":"<<a.show_frame<<",\"showable\":"<<a.showable<<",\"error_resilient\":"<<a.error_resilient<<",\"disable_cdf\":"<<a.disable_cdf<<",\"screen_tools\":"<<a.screen_tools<<",\"integer_mv_signaled\":"<<a.integer_mv_signaled<<",\"integer_mv\":"<<a.integer_mv<<",\"current_frame_id\":"<<a.current_frame_id<<",\"size_override\":"<<a.size_override<<",\"order_hint\":"<<a.order_hint<<",\"primary_ref\":"<<a.primary_ref<<",\"refresh_flags\":"<<a.refresh_flags<<",\"upscaled_width\":"<<a.upscaled_width<<",\"width\":"<<a.width<<",\"height\":"<<a.height<<",\"use_superres\":"<<a.use_superres<<",\"superres_denom\":"<<a.superres_denom<<",\"render_different\":"<<a.render_different<<",\"render_width\":"<<a.render_width<<",\"render_height\":"<<a.render_height<<",\"mi_cols\":"<<a.mi_cols<<",\"mi_rows\":"<<a.mi_rows<<",\"intrabc\":"<<a.intrabc<<",\"disable_end_cdf\":"<<a.disable_end_cdf<<",\"tile_info_bit_offset\":"<<a.tile_info_bit_offset<<"}\n";
    return 0;
}catch(const cpv::Av1FrameUnsupported& e){std::cerr<<e.what()<<'\n';return 3;}
catch(const cpv::Av1SequenceUnsupported& e){std::cerr<<e.what()<<'\n';return 3;}
catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 2;}}
