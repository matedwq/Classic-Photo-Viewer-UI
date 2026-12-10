#include "heif_properties.hpp"
#include <fstream>
#include <iostream>
#include <stdexcept>
int main(int argc,char** argv){try{
    if(argc!=2)throw std::runtime_error("usage: heif_properties_probe input");
    std::ifstream in(argv[1],std::ios::binary|std::ios::ate);
    if(!in)throw std::runtime_error("open");
    const auto n=in.tellg();if(n<0||n>std::streamoff(256u*1024u*1024u))throw std::runtime_error("size");
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(n));in.seekg(0);
    if(!bytes.empty()&&!in.read(reinterpret_cast<char*>(bytes.data()),static_cast<std::streamsize>(bytes.size())))throw std::runtime_error("read");
    const auto p=cpv::parse_heif_properties(bytes);
    std::cout<<p.items.primary_id<<' '<<p.properties.size()<<' '<<p.associations.size()<<' '<<p.references.size()<<'\n';
    for(const auto& b:p.properties)std::cout<<b.type<<' '<<b.offset<<' '<<b.size<<' '<<b.payload_offset<<' '<<b.payload_size<<'\n';
    for(const auto& a:p.associations)std::cout<<a.item_id<<' '<<a.property_index<<' '<<a.essential<<'\n';
    for(const auto& r:p.references){
        std::cout<<r.type<<' '<<r.from<<' '<<r.to.size();
        for(auto v:r.to)std::cout<<' '<<v;std::cout<<'\n';
    }
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
