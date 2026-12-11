#include "hevc_reconstruct.hpp"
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
            auto image=reconstruct_hevc_picture(p,[&](const HevcReconstructedBlock& z){
                std::cout<<"E "<<i.id<<' '<<z.component<<' '<<z.x<<' '<<z.y<<' '<<z.log2_size<<' '<<z.mode;
                for(auto j=z.references.left.rbegin();j!=z.references.left.rend();++j)std::cout<<' '<<*j;
                std::cout<<' '<<z.references.corner;
                for(int v:z.references.top)std::cout<<' '<<v;
                std::cout<<'\n'<<"P "<<i.id<<' '<<z.component<<' '<<z.x<<' '<<z.y<<' '<<z.log2_size<<' '<<z.mode;
                for(int v:z.prediction)std::cout<<' '<<v;
                std::cout<<'\n'<<"R "<<i.id<<' '<<z.component<<' '<<z.x<<' '<<z.y<<' '<<z.log2_size<<' '<<unsigned(z.coded);
                for(int v:z.pixels)std::cout<<' '<<v;
                std::cout<<'\n';
            });
            std::cout<<"END "<<i.id<<' '<<image.syntax.ctus<<' '<<image.blocks<<' '<<image.samples<<' '
                     <<image.coded_blocks<<' '<<image.bit_depth<<' '<<image.chroma<<' '
                     <<image.planes[0].width<<' '<<image.planes[0].height<<'\n';
        }
    }else throw std::runtime_error("mode");
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
