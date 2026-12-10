#include "hevc_parameter_core.hpp"
#include <fstream>
#include <iostream>
#include <stdexcept>
int main(int argc,char** argv){try{
    if(argc!=3)throw std::runtime_error("usage: hevc_core_probe 32|33 rbsp");
    std::ifstream in(argv[2],std::ios::binary|std::ios::ate);if(!in)throw std::runtime_error("open");
    const auto len=in.tellg();if(len<0||len>std::streamoff(64u*1024u*1024u))throw std::runtime_error("size");
    cpv::HevcNal n;n.type=static_cast<std::uint8_t>(std::stoi(argv[1]));n.rbsp.resize(static_cast<std::size_t>(len));in.seekg(0);
    if(!n.rbsp.empty()&&!in.read(reinterpret_cast<char*>(n.rbsp.data()),static_cast<std::streamsize>(n.rbsp.size())))throw std::runtime_error("read");
    if(n.type==32){
        auto v=cpv::parse_hevc_vps(n);
        std::cout<<32<<' '<<v.prefix.id<<' '<<v.timing<<' '<<v.units_in_tick<<' '<<v.time_scale<<' '<<v.poc_proportional<<' '<<v.ticks_minus1;
    }else if(n.type==33){
        auto s=cpv::parse_hevc_sps_core(n);
        std::cout<<33<<' '<<s.prefix.id<<' '<<s.consumed_bits<<' '<<s.scaling_enabled<<' '<<s.scaling_present<<' '<<s.amp<<' '<<s.sao<<' '<<s.pcm<<' '<<s.pcm_luma_depth<<' '<<s.pcm_chroma_depth<<' '<<s.pcm_min_log2<<' '<<s.pcm_max_log2<<' '<<s.pcm_filter_disabled<<' '<<s.temporal_mvp<<' '<<s.strong_smoothing<<' '<<s.vui_present<<' '<<s.scaling.size();
        for(const auto& x:s.scaling){
            std::cout<<' '<<x.size_id<<' '<<x.matrix_id<<' '<<x.explicit_mode<<' '<<x.pred_delta<<' '<<x.dc_minus8<<' '<<x.deltas.size();
            for(auto d:x.deltas)std::cout<<' '<<d;
        }
        std::cout<<' '<<s.short_term.size();
        for(const auto& x:s.short_term){
            std::cout<<' '<<x.predicted<<' '<<x.shift<<' '<<x.refs.size();
            for(const auto& z:x.refs)std::cout<<' '<<z.delta<<' '<<z.used;
        }
        std::cout<<' '<<s.long_term_present<<' '<<s.long_term.size();
        for(const auto& x:s.long_term)std::cout<<' '<<x.poc_lsb<<' '<<x.used;
    }else throw std::runtime_error("parameter type");
    std::cout<<'\n';return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
