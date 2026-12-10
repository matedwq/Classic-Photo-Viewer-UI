#include "hevc_tu.hpp"
#include "hevc_substreams.hpp"
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
namespace {
void dump(const cpv::HevcTu& t){
    std::cout<<t.x<<' '<<t.y<<' '<<t.log2_size<<' '<<t.depth<<' '<<t.chroma_x<<' '<<t.chroma_y<<' '<<t.chroma_log2<<' '
             <<t.y_cbf<<' '<<t.cb_cbf<<' '<<t.cr_cbf<<' '<<t.qp_read<<' '<<t.qp_delta<<'\n';
}
}
int main(int argc,char** argv){try{
    using namespace cpv;
    if(argc==2&&std::string(argv[1])=="fixture"){
        HevcTransformConfig cfg;HevcIntraCu cu;unsigned nxn,en;int qp;std::string hex;
        if(!(std::cin>>qp>>cu.log2_size>>nxn>>cfg.min_log2>>cfg.max_log2>>cfg.intra_depth>>cfg.chroma>>cfg.bit_depth>>en>>hex)||
           nxn>1||en>1||hex.size()%2||hex.size()>4096)throw std::runtime_error("fixture");
        cu.nxn=nxn!=0;cfg.qp_delta_enabled=en!=0;
        auto digit=[](char v)->unsigned{if(v>='0'&&v<='9')return v-'0';if(v>='a'&&v<='f')return v-'a'+10;throw std::runtime_error("hex");};
        std::vector<std::uint8_t> data;
        for(std::size_t i=0;i<hex.size();i+=2)data.push_back(static_cast<std::uint8_t>(digit(hex[i])*16+digit(hex[i+1])));
        HevcCabac a(data);auto c=init_hevc_transform_contexts(qp);HevcQpDeltaState q;
        std::vector<HevcTu> leaves;
        bool complete=read_hevc_transform_tree(a,c,cfg,cu,q,[&](const HevcTu& t,HevcCabac&){leaves.push_back(t);return true;});
        auto bits=a.bits_read();if(!complete||!a.terminate())throw std::runtime_error("fixture termination");
        for(const auto& t:leaves)dump(t);
        std::cout<<"BITS "<<bits<<'\n';
    }else if(argc==3&&std::string(argv[1])=="heif"){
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
            if(!scope.initial_candidate()){std::cout<<i.id<<" SKIP "<<scope.deferred_flags<<'\n';continue;}
            std::size_t bits=0;auto x=inspect_hevc_first_tu(p,bits);
            std::cout<<i.id<<" PREFIX "<<bits<<' ';dump(x);
        }
    }else throw std::runtime_error("mode");
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
