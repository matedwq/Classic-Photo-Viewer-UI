#include "avif_container.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
int main(int argc,char** argv){try{
    const bool direct=argc==4&&std::string(argv[3])=="--validate-direct-header";
    if(argc!=3&&!direct)throw std::runtime_error("usage: avif_container_probe INPUT OUTPUT_OBU [--validate-direct-header]");
    std::ifstream f(std::filesystem::path(argv[1]),std::ios::binary|std::ios::ate);
    if(!f)throw std::runtime_error("input open");
    const auto n=f.tellg();if(n<0||n>std::streamoff(256u*1024u*1024u))throw std::runtime_error("input budget");
    std::vector<std::uint8_t> b(static_cast<std::size_t>(n));f.seekg(0);
    if(!f.read(reinterpret_cast<char*>(b.data()),static_cast<std::streamsize>(b.size())))throw std::runtime_error("input read");
    const auto p=cpv::parse_avif_primary(b);
    if(direct)(void)cpv::inspect_avif_direct_headers(p);
    std::ofstream out(std::filesystem::path(argv[2]),std::ios::binary|std::ios::trunc);
    out.write(reinterpret_cast<const char*>(p.data.data()),static_cast<std::streamsize>(p.data.size()));out.close();
    if(!out)throw std::runtime_error("output write");
    std::cout<<"{\"id\":"<<p.id<<",\"width\":"<<p.width<<",\"height\":"<<p.height
        <<",\"profile\":"<<unsigned(p.config.profile)<<",\"level\":"<<unsigned(p.config.level)
        <<",\"depth\":"<<unsigned(p.config.depth)<<",\"monochrome\":"<<int(p.config.monochrome)
        <<",\"subsampling_x\":"<<int(p.config.subsampling_x)<<",\"subsampling_y\":"<<int(p.config.subsampling_y)
        <<",\"bytes\":"<<p.data.size()<<",\"extents\":[";
    for(std::size_t i=0;i<p.extents.size();++i){if(i)std::cout<<',';std::cout<<'['<<p.extents[i].offset<<','<<p.extents[i].size<<']';}
    std::cout<<"],\"obus\":[";
    for(std::size_t i=0;i<p.obus.size();++i){const auto& o=p.obus[i];if(i)std::cout<<',';std::cout<<'['<<unsigned(o.type)<<','<<o.offset<<','<<o.payload_offset<<','<<o.payload_size<<']';}
    std::cout<<"]}\n";return 0;
}catch(const cpv::AvifUnsupported& e){std::cerr<<"UNSUPPORTED: "<<e.what()<<'\n';return 3;}
catch(const std::exception& e){std::cerr<<"INVALID/ERROR: "<<e.what()<<'\n';return 2;}}
