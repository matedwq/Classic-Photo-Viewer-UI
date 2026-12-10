#include "heif_typed.hpp"
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <type_traits>
int main(int argc,char** argv){try{
    if(argc!=2)throw std::runtime_error("usage: heif_typed_probe input");
    std::ifstream in(argv[1],std::ios::binary|std::ios::ate);
    if(!in)throw std::runtime_error("open");const auto n=in.tellg();
    if(n<0||n>std::streamoff(256u*1024u*1024u))throw std::runtime_error("size");
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(n));in.seekg(0);
    if(!bytes.empty()&&!in.read(reinterpret_cast<char*>(bytes.data()),static_cast<std::streamsize>(bytes.size())))throw std::runtime_error("read");
    const auto t=cpv::parse_heif_typed(bytes);
    std::cout<<t.graph.items.primary_id<<' '<<t.values.size()<<'\n';
    for(std::size_t i=0;i<t.values.size();++i){
        const auto& value=t.values[i];std::cout<<t.graph.properties[i].type<<' '<<value.index();
        auto range=[&](const cpv::HeifExtent& r){std::cout<<' '<<r.offset<<' '<<r.size;};
        std::visit([&](const auto& x){
            using T=std::decay_t<decltype(x)>;
            if constexpr(std::is_same_v<T,cpv::HeifSpatial>)std::cout<<' '<<x.width<<' '<<x.height;
            else if constexpr(std::is_same_v<T,cpv::HeifPixelInfo>){std::cout<<' '<<x.depths.size();for(auto d:x.depths)std::cout<<' '<<unsigned(d);}
            else if constexpr(std::is_same_v<T,cpv::HeifRotation>)std::cout<<' '<<unsigned(x.quarter_turns_ccw);
            else if constexpr(std::is_same_v<T,cpv::HeifMirror>)std::cout<<' '<<unsigned(x.axis);
            else if constexpr(std::is_same_v<T,cpv::HeifAperture>)std::cout<<' '<<x.width_n<<' '<<x.width_d<<' '<<x.height_n<<' '<<x.height_d<<' '<<x.horizontal_n<<' '<<x.horizontal_d<<' '<<x.vertical_n<<' '<<x.vertical_d;
            else if constexpr(std::is_same_v<T,cpv::HeifAspect>)std::cout<<' '<<x.horizontal<<' '<<x.vertical;
            else if constexpr(std::is_same_v<T,cpv::HeifColor>){std::cout<<' '<<x.type<<' '<<x.primaries<<' '<<x.transfer<<' '<<x.matrix<<' '<<x.full_range;range(x.profile);}
            else if constexpr(std::is_same_v<T,cpv::HeifAux>){std::cout<<' '<<x.type.size();for(unsigned char c:x.type)std::cout<<' '<<unsigned(c);range(x.subtype);}
            else if constexpr(std::is_same_v<T,cpv::HevcConfig>){
                std::cout<<' '<<unsigned(x.profile_space)<<' '<<x.tier<<' '<<unsigned(x.profile_idc)<<' '<<x.compatibility<<' '<<x.constraints<<' '<<unsigned(x.level_idc)<<' '<<x.min_spatial_segmentation<<' '<<unsigned(x.parallelism)<<' '<<unsigned(x.chroma_format)<<' '<<unsigned(x.luma_depth)<<' '<<unsigned(x.chroma_depth)<<' '<<x.average_frame_rate<<' '<<unsigned(x.constant_frame_rate)<<' '<<unsigned(x.temporal_layers)<<' '<<x.temporal_nested<<' '<<unsigned(x.length_bytes)<<' '<<x.arrays.size();
                for(const auto& a:x.arrays){std::cout<<' '<<unsigned(a.type)<<' '<<a.complete<<' '<<a.units.size();for(const auto& u:a.units)range(u);}
            }
        },value);
        std::cout<<'\n';
    }
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
