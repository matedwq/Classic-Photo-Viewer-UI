#include "bmff.hpp"
#include <fstream>
#include <iostream>
#include <stdexcept>
int main(int argc,char** argv){try{
    if(argc!=2)throw std::runtime_error("usage: bmff_probe input");
    std::ifstream in(argv[1],std::ios::binary|std::ios::ate);
    if(!in)throw std::runtime_error("open");const auto n=in.tellg();
    if(n<0||n>std::streamoff(256u*1024u*1024u))throw std::runtime_error("input size");
    std::vector<std::uint8_t> b(static_cast<std::size_t>(n));in.seekg(0);
    if(!b.empty()&&!in.read(reinterpret_cast<char*>(b.data()),static_cast<std::streamsize>(b.size())))throw std::runtime_error("read");
    const auto f=cpv::parse_bmff(b);
    std::cout<<f.major_brand<<' '<<f.minor_version<<' '<<f.heif_brand<<' '<<f.hevc_brand<<' '<<f.av1_brand<<' '<<f.sequence_brand<<' '<<f.compatible_brands.size();
    for(auto x:f.compatible_brands)std::cout<<' '<<x;std::cout<<'\n';
    auto print=[](const cpv::BmffBox& box,unsigned level){
        std::cout<<level<<' '<<box.type<<' '<<box.offset<<' '<<box.size<<' '<<box.payload_offset<<' '<<box.payload_size<<' '<<bool(box.user_type);
        if(box.user_type)for(auto v:*box.user_type)std::cout<<' '<<unsigned(v);
        std::cout<<'\n';
    };
    for(const auto& box:f.top)print(box,0);
    for(const auto& box:f.meta_children)print(box,1);
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
