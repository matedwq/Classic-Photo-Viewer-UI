#include "hevc_dequant.hpp"
#include "hevc_substreams.hpp"
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
int main(int argc,char** argv){try{
    using namespace cpv;
    if(argc==3&&std::string(argv[1])=="heif"){
        std::ifstream in(argv[2],std::ios::binary|std::ios::ate);if(!in)throw std::runtime_error("open");
        auto size=in.tellg();if(size<0||size>std::streamoff(64u*1024u*1024u))throw std::runtime_error("size");
        std::vector<std::uint8_t> b(static_cast<std::size_t>(size));in.seekg(0);
        if(!b.empty()&&!in.read(reinterpret_cast<char*>(b.data()),static_cast<std::streamsize>(b.size())))throw std::runtime_error("read");
        auto h=parse_heif_typed(b);
        for(const auto& i:h.graph.items.items)if(i.type==fourcc('h','v','c','1')){
            const HevcConfig* cfg=nullptr;
            for(const auto& assoc:h.graph.associations)if(assoc.item_id==i.id&&assoc.property_index)
                if(auto* v=std::get_if<HevcConfig>(&h.values[assoc.property_index-1])){if(cfg)throw std::runtime_error("duplicate config");cfg=v;}
            if(!cfg)throw std::runtime_error("config");
            auto p=parse_hevc_picture(b,i,*cfg);
            auto scope=inspect_hevc_scope(p);
            if(!scope.initial_candidate()){std::cout<<"SKIP "<<i.id<<' '<<scope.deferred_flags<<'\n';continue;}
            std::cout<<"ITEM "<<i.id<<'\n';
            std::uint64_t count=0,blocks=0;
            auto summary=inspect_hevc_dequant_slice(p,[&](const HevcDequantBlock& z){
                unsigned n=1u<<z.log2_size;++blocks;
                std::cout<<"QP "<<i.id<<' '<<z.component<<' '<<z.x<<' '<<z.y<<' '<<z.log2_size<<' '<<z.effective_qp<<' '<<z.luma_qp<<'\n';
                // Include every position, even quantized values that become zero.
                for(unsigned y=0;y<n;++y)for(unsigned x=0;x<n;++x){
                    int v=z.coefficients[y*n+x];
                    if(v){++count;std::cout<<"Q "<<i.id<<' '<<z.component<<' '<<z.x<<' '<<z.y<<' '<<z.log2_size<<' '<<x<<' '<<y<<' '<<v<<'\n';}
                }
            });
            if(blocks!=summary.coded_blocks)throw std::runtime_error("HEVC dequant block count");
            std::cout<<"END "<<i.id<<' '<<summary.ctus<<' '<<blocks<<' '<<count<<'\n';
        }
    }else throw std::runtime_error("mode");
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
