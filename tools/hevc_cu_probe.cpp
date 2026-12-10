#include "hevc_cu.hpp"
#include "hevc_substreams.hpp"
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
namespace {
void dump(const cpv::HevcIntraCu& v){
    std::cout<<v.x<<' '<<v.y<<' '<<v.log2_size<<' '<<v.depth<<' '<<v.nxn;
    for(auto m:v.luma)std::cout<<' '<<m;
    std::cout<<' '<<v.chroma_mode<<'\n';
}
}
int main(int argc,char** argv){try{
    using namespace cpv;
    if(argc==2&&std::string(argv[1])=="fixture"){
        HevcFirstCtuConfig x;unsigned y,c;int qp;std::string hex;
        if(!(std::cin>>qp>>x.width>>x.height>>x.min_cb_log2>>x.ctb_log2>>x.chroma>>x.luma_depth>>x.chroma_depth>>y>>c>>hex)||
           y>1||c>1||hex.size()%2||hex.size()>4096)throw std::runtime_error("fixture");
        x.sao_luma=y!=0;x.sao_chroma=c!=0;
        auto digit=[](char v)->unsigned{if(v>='0'&&v<='9')return v-'0';if(v>='a'&&v<='f')return v-'a'+10;throw std::runtime_error("hex");};
        std::vector<std::uint8_t> data;
        for(std::size_t i=0;i<hex.size();i+=2)data.push_back(static_cast<std::uint8_t>(digit(hex[i])*16+digit(hex[i+1])));
        HevcCabac a(data);auto ctx=init_hevc_intra_contexts(qp);
        auto pre=read_hevc_first_ctu(a,ctx,x);
        std::vector<HevcIntraCu> leaves;
        bool complete=read_hevc_first_cu_tree(a,ctx,x,pre,[&](const HevcIntraCu& v,HevcCabac&,HevcIntraContexts&){leaves.push_back(v);return true;});
        auto bits=a.bits_read();
        if(!complete||!a.terminate())throw std::runtime_error("fixture termination");
        for(const auto& v:leaves)dump(v);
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
            std::size_t bits=0;auto x=inspect_hevc_first_cu(p,bits);
            std::cout<<i.id<<" PREFIX "<<bits<<' ';dump(x);
        }
    }else throw std::runtime_error("mode");
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
