#include "webp_vp8.hpp"
#include <fstream>
#include <iostream>
#include <stdexcept>
int main(int argc,char** argv){try{
    if(argc!=2)throw std::runtime_error("usage: webp_vp8_probe input.webp");
    std::ifstream in(argv[1],std::ios::binary|std::ios::ate);if(!in)throw std::runtime_error("open");
    const auto n=in.tellg();if(n<0||n>std::streamoff(256u*1024u*1024u))throw std::runtime_error("input limit");
    std::vector<std::uint8_t> b(static_cast<std::size_t>(n));in.seekg(0);
    if(!b.empty()&&!in.read(reinterpret_cast<char*>(b.data()),static_cast<std::streamsize>(b.size())))throw std::runtime_error("read");
    const auto c=cpv::parse_webp(b);
    if(c.animated||c.frames.size()!=1||c.frames[0].codec!=cpv::WebpCodec::vp8)throw std::runtime_error("not static VP8");
    const auto f=c.frames[0];const auto h=cpv::read_vp8_header(std::span<const std::uint8_t>(b).subspan(f.image.offset,f.image.size));
    std::cout<<h.width<<' '<<h.height<<' '<<h.version<<' '<<h.horizontal_scale<<' '<<h.vertical_scale<<' '<<h.color_space<<' '<<h.clamping<<' '<<h.segmented<<' '<<h.update_map<<' '<<h.update_features<<' '<<h.absolute<<' '<<h.simple_filter<<' '<<h.filter_level<<' '<<h.sharpness<<' '<<h.filter_deltas<<' '<<h.update_filter_deltas<<' '<<h.quantizer<<' '<<h.refresh_entropy<<' '<<h.control.size<<' '<<h.coefficients.size()<<'\n';
    auto line=[](const auto& a){for(auto v:a)std::cout<<v<<' ';std::cout<<'\n';};
    line(h.segment_quant);line(h.segment_filter);line(h.segment_prob);line(h.ref_delta);line(h.mode_delta);line(h.quant_delta);
    for(auto p:h.coefficients)std::cout<<p.offset<<' '<<p.size<<'\n';
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
