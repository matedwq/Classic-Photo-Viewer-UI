#include "hevc_sps.hpp"
#include <fstream>
#include <iostream>
#include <stdexcept>
int main(int argc,char** argv){try{
    if(argc!=2)throw std::runtime_error("usage: hevc_sps_probe rbsp");
    std::ifstream in(argv[1],std::ios::binary|std::ios::ate);if(!in)throw std::runtime_error("open");
    const auto len=in.tellg();if(len<0||len>std::streamoff(64u*1024u*1024u))throw std::runtime_error("size");
    cpv::HevcNal n;n.type=33;n.rbsp.resize(static_cast<std::size_t>(len));in.seekg(0);
    if(!n.rbsp.empty()&&!in.read(reinterpret_cast<char*>(n.rbsp.data()),static_cast<std::streamsize>(n.rbsp.size())))throw std::runtime_error("read");
    auto s=cpv::parse_hevc_sps(n);
    std::cout<<s.core.prefix.id<<' '<<bool(s.vui)<<' '<<s.extension_present<<' '<<s.range_extension<<' '<<s.range_flags;
    if(s.vui){
        const auto& v=*s.vui;
        std::cout<<' '<<v.aspect_present<<' '<<v.aspect_idc<<' '<<v.sar_width<<' '<<v.sar_height<<' '<<v.overscan_present<<' '<<v.overscan_appropriate
        <<' '<<v.signal_present<<' '<<v.video_format<<' '<<v.full_range<<' '<<v.color_present<<' '<<v.primaries<<' '<<v.transfer<<' '<<v.matrix
        <<' '<<v.chroma_location_present<<' '<<v.chroma_top<<' '<<v.chroma_bottom<<' '<<v.neutral_chroma<<' '<<v.field_seq<<' '<<v.frame_field_info<<' '<<v.display_window;
        for(auto x:v.display_offsets)std::cout<<' '<<x;
        std::cout<<' '<<v.timing<<' '<<v.units_in_tick<<' '<<v.time_scale<<' '<<v.poc_proportional<<' '<<v.ticks_minus1
        <<' '<<v.restriction<<' '<<v.tiles_fixed<<' '<<v.mv_over_boundaries<<' '<<v.restricted_refs<<' '<<v.segmentation
        <<' '<<v.bytes_denom<<' '<<v.bits_denom<<' '<<v.mv_horizontal<<' '<<v.mv_vertical;
    }
    std::cout<<'\n';return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
