#include "hevc_integrated.hpp"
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
            auto summary=inspect_hevc_integrated_slice(p,[&](unsigned ox,unsigned oy,const HevcIntegratedCtu& ctu){
                for(const auto& cu:ctu.cus)for(const auto& u:cu.tus)for(unsigned c=0;c<3;++c){
                    const auto& z=u.residual[c];if(!z)continue;
                    // Reference x0/y0 are luma-grid origins even for 4:2:0.
                    unsigned px=ox+(c?2*u.syntax.chroma_x:u.syntax.x);
                    unsigned py=oy+(c?2*u.syntax.chroma_y:u.syntax.y);
                    unsigned log=z->last.log2_size,n=1u<<log;
                    if(z->coefficients.size()!=n*n)throw std::runtime_error("trace block size");
                    for(unsigned y=0;y<n;++y)for(unsigned x=0;x<n;++x){
                        int v=z->coefficients[y*n+x];if(v)
                            std::cout<<"Q "<<i.id<<' '<<c<<' '<<px<<' '<<py<<' '<<log<<' '<<x<<' '<<y<<' '<<v<<'\n';
                    }
                }
            });
            std::cout<<"END "<<i.id<<' '<<summary.ctus<<' '<<summary.coded_blocks<<' '<<summary.nonzero<<'\n';
        }
    }else throw std::runtime_error("mode");
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
