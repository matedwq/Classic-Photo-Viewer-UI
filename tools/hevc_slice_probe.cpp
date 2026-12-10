#include "hevc_integrated.hpp"
#include "hevc_substreams.hpp"
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
namespace {
void dump(const cpv::HevcSliceSummary& v){
    std::cout<<v.ctus<<' '<<v.cus<<' '<<v.tus<<' '<<v.qgs<<' '<<v.qp_reads<<' '<<v.coded_blocks<<' '
             <<v.nonzero<<' '<<v.sao_left<<' '<<v.sao_up<<' '<<v.end_flags<<' '<<v.bits<<'\n';
}
}
int main(int argc,char** argv){try{
    using namespace cpv;
    if(argc==2&&std::string(argv[1])=="fixture"){
        int qp;unsigned ch,bd,en,hide,finish,sao;std::string hex;HevcIntegratedConfig cfg;
        auto& x=cfg.ctu;auto& t=cfg.transform;
        if(!(std::cin>>qp>>x.width>>x.height>>x.min_cb_log2>>x.ctb_log2>>ch>>bd>>t.min_log2>>t.max_log2>>t.intra_depth>>en>>cfg.qp_delta_depth>>hide>>finish>>sao>>hex)||
           en>1||hide>1||finish>1||sao>1||hex.size()%2||hex.size()>65536)throw std::runtime_error("fixture");
        x.chroma=t.chroma=ch;x.luma_depth=x.chroma_depth=t.bit_depth=bd;t.qp_delta_enabled=en!=0;
        cfg.sign_hiding=hide!=0;cfg.expect_end=finish!=0;x.sao_luma=sao!=0;
        auto digit=[](char v)->unsigned{if(v>='0'&&v<='9')return v-'0';if(v>='a'&&v<='f')return v-'a'+10;throw std::runtime_error("hex");};
        std::vector<std::uint8_t> data;
        for(std::size_t i=0;i<hex.size();i+=2)data.push_back(static_cast<std::uint8_t>(digit(hex[i])*16+digit(hex[i+1])));
        HevcCabac a(data);dump(read_hevc_integrated_slice(a,qp,cfg));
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
            try{
                auto x=inspect_hevc_integrated_slice(p);
                std::cout<<i.id<<" SLICE "<<p.ctb_width*p.ctb_height<<' ';dump(x);
            }catch(const std::exception& e){std::cout<<i.id<<" FAIL "<<e.what()<<'\n';}
        }
    }else throw std::runtime_error("mode");
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
