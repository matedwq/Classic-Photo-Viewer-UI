#include "heif_direct.hpp"
#include <fstream>
#include <iostream>
int main(int argc,char** argv){try{
    if(argc!=2)return 2;
    std::ifstream in(argv[1],std::ios::binary|std::ios::ate);
    if(!in)throw std::runtime_error("open");
    auto n=in.tellg();if(n<=0||n>std::streamoff(256u*1024u*1024u))throw std::runtime_error("size");
    std::vector<std::uint8_t> b(static_cast<std::size_t>(n));in.seekg(0);
    if(!in.read(reinterpret_cast<char*>(b.data()),static_cast<std::streamsize>(b.size())))throw std::runtime_error("read");
    auto im=cpv::decode_heif_direct_primary(b);
    std::cout<<im.width<<' '<<im.height;
    for(auto v:im.pixels)std::cout<<' '<<unsigned(v);std::cout<<'\n';
    return 0;
}catch(const cpv::HeifUnsupported& e){std::cerr<<e.what()<<'\n';return 3;}
catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
