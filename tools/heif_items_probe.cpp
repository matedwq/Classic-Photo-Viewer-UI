#include "heif_items.hpp"
#include <fstream>
#include <iostream>
#include <stdexcept>
int main(int argc,char** argv){try{
    if(argc!=2)throw std::runtime_error("usage: heif_items_probe input");
    std::ifstream in(argv[1],std::ios::binary|std::ios::ate);
    if(!in)throw std::runtime_error("open");
    const auto n=in.tellg();if(n<0||n>std::streamoff(256u*1024u*1024u))throw std::runtime_error("size");
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(n));in.seekg(0);
    if(!bytes.empty()&&!in.read(reinterpret_cast<char*>(bytes.data()),static_cast<std::streamsize>(bytes.size())))throw std::runtime_error("read");
    auto a=cpv::parse_heif_items(bytes);
    std::cout<<a.primary_id<<' '<<a.items.size()<<'\n';
    for(const auto& i:a.items){
        std::cout<<i.id<<' '<<i.type<<' '<<i.hidden<<' '<<i.located<<' '<<unsigned(i.method)<<' '<<i.total_size<<' '<<i.extents.size();
        for(const auto& e:i.extents)std::cout<<' '<<e.offset<<' '<<e.size;
        std::cout<<'\n';
    }
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
