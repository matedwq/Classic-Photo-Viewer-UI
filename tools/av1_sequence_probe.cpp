#include "av1_sequence.hpp"
#include "av1_obu.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
int main(int argc,char** argv){try{
    if(argc!=2)throw std::runtime_error("usage: av1_sequence_probe ITEM_OBU");
    std::ifstream f(std::filesystem::path(argv[1]),std::ios::binary|std::ios::ate);
    if(!f)throw std::runtime_error("input open");
    const auto n=f.tellg();
    if(n<=0||n>std::streamoff(256u*1024u*1024u))throw std::runtime_error("input bounds");
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(n));f.seekg(0);
    if(!f.read(reinterpret_cast<char*>(bytes.data()),static_cast<std::streamsize>(bytes.size())))throw std::runtime_error("input read");
    const auto obus=cpv::parse_av1_obus(bytes);
    const cpv::Av1Obu* seq=nullptr;
    for(const auto& o:obus)if(o.type==1){if(seq)throw std::runtime_error("duplicate sequence");seq=&o;}
    if(!seq)throw std::runtime_error("missing sequence");
    const auto s=cpv::parse_av1_sequence(std::span<const std::uint8_t>(bytes).subspan(seq->payload_offset,seq->payload_size));
    std::cout<<"{\"profile\":"<<s.profile<<",\"level\":"<<s.level<<",\"tier\":"<<s.tier<<",\"still_picture\":"<<s.still_picture<<",\"reduced\":"<<s.reduced<<",\"width_bits\":"<<s.width_bits<<",\"height_bits\":"<<s.height_bits<<",\"max_width\":"<<s.max_width<<",\"max_height\":"<<s.max_height<<",\"initial_delay_present\":"<<s.initial_delay_present<<",\"initial_delay_minus_one\":"<<s.initial_delay_minus_one<<",\"frame_id_present\":"<<s.frame_id_present<<",\"delta_frame_id_length\":"<<s.delta_frame_id_length<<",\"frame_id_length\":"<<s.frame_id_length<<",\"sb128\":"<<s.sb128<<",\"filter_intra\":"<<s.filter_intra<<",\"intra_edge_filter\":"<<s.intra_edge_filter<<",\"interintra\":"<<s.interintra<<",\"masked_compound\":"<<s.masked_compound<<",\"warped_motion\":"<<s.warped_motion<<",\"dual_filter\":"<<s.dual_filter<<",\"order_hint\":"<<s.order_hint<<",\"jnt_comp\":"<<s.jnt_comp<<",\"ref_frame_mvs\":"<<s.ref_frame_mvs<<",\"screen_tools\":"<<s.screen_tools<<",\"integer_mv\":"<<s.integer_mv<<",\"order_hint_bits\":"<<s.order_hint_bits<<",\"superres\":"<<s.superres<<",\"cdef\":"<<s.cdef<<",\"restoration\":"<<s.restoration<<",\"depth\":"<<s.depth<<",\"mono\":"<<s.mono<<",\"color_description\":"<<s.color_description<<",\"primaries\":"<<s.primaries<<",\"transfer\":"<<s.transfer<<",\"matrix\":"<<s.matrix<<",\"full_range\":"<<s.full_range<<",\"sx\":"<<s.sx<<",\"sy\":"<<s.sy<<",\"chroma_position\":"<<s.chroma_position<<",\"separate_uv_delta_q\":"<<s.separate_uv_delta_q<<",\"film_grain\":"<<s.film_grain<<"}\n";
    return 0;
}catch(const cpv::Av1SequenceUnsupported& e){std::cerr<<e.what()<<'\n';return 3;}
catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 2;}}
