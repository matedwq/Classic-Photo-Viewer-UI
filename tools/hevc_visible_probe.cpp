#include "hevc_visible.hpp"
#include "hevc_substreams.hpp"
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string_view>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
int main(int argc,char** argv){try{
    using namespace cpv;
    const bool audit=argc==3&&std::string_view(argv[2])=="--profile-audit";
    const bool binary=argc==3&&std::string_view(argv[2])=="--binary";
    if(argc!=2&&!audit&&!binary)throw std::runtime_error("file argument");
#ifdef _WIN32
    if(binary&&_setmode(_fileno(stdout),_O_BINARY)==-1)throw std::runtime_error("binary stdout");
#endif
    unsigned binary_items=0;
    auto u32=[](std::uint32_t v){for(unsigned i=0;i<4;++i)std::cout.put(static_cast<char>((v>>(8*i))&255));};
    std::ifstream in(argv[1],std::ios::binary|std::ios::ate);if(!in)throw std::runtime_error("open");
    auto size=in.tellg();if(size<=0||size>std::streamoff(64u*1024u*1024u))throw std::runtime_error("size");
    std::vector<std::uint8_t> b(static_cast<std::size_t>(size));in.seekg(0);
    if(!in.read(reinterpret_cast<char*>(b.data()),static_cast<std::streamsize>(b.size())))throw std::runtime_error("read");
    auto h=parse_heif_typed(b);
    for(const auto& i:h.graph.items.items)if(i.type==fourcc('h','v','c','1')){
        const HevcConfig* cfg=nullptr;
        for(const auto& assoc:h.graph.associations)if(assoc.item_id==i.id&&assoc.property_index)
            if(auto* v=std::get_if<HevcConfig>(&h.values[assoc.property_index-1])){if(cfg)throw std::runtime_error("duplicate config");cfg=v;}
        if(!cfg)throw std::runtime_error("config");
        auto p=parse_hevc_picture(b,i,*cfg);auto scope=inspect_hevc_scope(p);
        if(audit){
            const auto& x=p.sps.core.prefix;const auto& pr=x.ptl.general;
            // Report actual production scope; no profile mutation.
            std::cout<<"AUDIT "<<i.id<<' '<<pr.idc<<' '<<pr.compatibility<<' '<<pr.constraints<<' '<<scope.deferred_flags<<' '<<0<<'\n';
        }
        if(binary&&!scope.initial_candidate())throw std::runtime_error("binary probe unsupported scope");
        if(!scope.initial_candidate()){std::cout<<"SKIP "<<i.id<<' '<<scope.deferred_flags<<'\n';continue;}
        auto image=reconstruct_hevc_visible(p);
        if(binary){
            if(++binary_items!=1||image.chroma!=1)throw std::runtime_error("binary probe requires one 420 item");
            std::cout.write("YUV1",4);u32(image.bit_depth);u32(3);
            for(unsigned c=0;c<3;++c){
                const auto& plane=image.planes[c];u32(plane.width);u32(plane.height);
                for(auto v:plane.samples){std::cout.put(static_cast<char>(v&255));std::cout.put(static_cast<char>(v>>8));}
            }
            continue;
        }
        const auto& x=p.sps.core.prefix;
        std::cout<<"ITEM "<<i.id<<' '<<image.bit_depth<<' '<<image.chroma<<' '<<x.width<<' '<<x.height<<' '<<x.left<<' '<<x.right<<' '<<x.top<<' '<<x.bottom<<'\n';
        for(unsigned c=0;c<(image.chroma?3u:1u);++c){
            const auto& plane=image.planes[c];
            std::cout<<"PLANE "<<c<<' '<<plane.width<<' '<<plane.height;
            for(auto v:plane.samples)std::cout<<' '<<v;
            std::cout<<'\n';
        }
        std::cout<<"END "<<i.id<<'\n';
    }
    if(binary&&(binary_items!=1||!std::cout))throw std::runtime_error("binary probe output");
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
