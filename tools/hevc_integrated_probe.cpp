#include "hevc_integrated.hpp"
#include "hevc_substreams.hpp"
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
namespace {
void dump(const cpv::HevcIntegratedCtu& v){
    std::cout<<"CTU "<<v.cus.size()<<' '<<v.qg_count<<' '<<v.qp_reads<<' '<<v.coded_blocks<<' '<<v.nonzero<<' '<<v.bits<<' '<<v.end_slice<<'\n';
    for(const auto& cu:v.cus){
        auto c=cu.syntax;
        std::cout<<"CU "<<c.x<<' '<<c.y<<' '<<c.log2_size<<' '<<c.depth<<' '<<c.nxn<<' '<<cu.tus.size()<<'\n';
        for(const auto& u:cu.tus){
            auto t=u.syntax;
            std::cout<<"TU "<<t.x<<' '<<t.y<<' '<<t.log2_size<<' '<<t.depth<<' '<<t.chroma_x<<' '<<t.chroma_y<<' '<<t.chroma_log2<<' '
                     <<t.y_cbf<<' '<<t.cb_cbf<<' '<<t.cr_cbf<<' '<<t.qp_read<<' '<<t.qp_delta<<' '<<u.qg_x<<' '<<u.qg_y<<' '<<u.luma_mode<<' '<<u.chroma_mode<<'\n';
            for(const auto& o:u.residual)if(o){
                std::cout<<"R "<<o->last.component<<' '<<o->last.log2_size;
                for(int k:o->coefficients)std::cout<<' '<<k;
                std::cout<<'\n';
            }
        }
    }
}
}
int main(int argc,char** argv){try{
    using namespace cpv;
    if(argc==2&&std::string(argv[1])=="fixture"){
        int qp;unsigned ch,bd,en,hide,finish;std::string hex;HevcIntegratedConfig cfg;
        auto& x=cfg.ctu;auto& t=cfg.transform;
        if(!(std::cin>>qp>>x.width>>x.height>>x.min_cb_log2>>x.ctb_log2>>ch>>bd>>t.min_log2>>t.max_log2>>t.intra_depth>>en>>cfg.qp_delta_depth>>hide>>finish>>hex)||
           en>1||hide>1||finish>1||hex.size()%2||hex.size()>65536)throw std::runtime_error("fixture");
        x.chroma=t.chroma=ch;x.luma_depth=x.chroma_depth=t.bit_depth=bd;t.qp_delta_enabled=en!=0;
        cfg.sign_hiding=hide!=0;cfg.expect_end=finish!=0;
        auto digit=[](char v)->unsigned{if(v>='0'&&v<='9')return v-'0';if(v>='a'&&v<='f')return v-'a'+10;throw std::runtime_error("hex");};
        std::vector<std::uint8_t> data;
        for(std::size_t i=0;i<hex.size();i+=2)data.push_back(static_cast<std::uint8_t>(digit(hex[i])*16+digit(hex[i+1])));
        HevcCabac a(data);dump(read_hevc_integrated_first_ctu(a,qp,cfg));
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
                auto x=inspect_hevc_integrated_first_ctu(p);
                unsigned tus=0;for(const auto& c:x.cus)tus+=static_cast<unsigned>(c.tus.size());
                std::cout<<i.id<<" CTU "<<x.cus.size()<<' '<<tus<<' '<<x.qg_count<<' '<<x.qp_reads<<' '<<x.coded_blocks<<' '<<x.nonzero<<' '<<x.bits<<' '<<x.end_slice<<'\n';
            }catch(const std::exception& e){std::cout<<i.id<<" FAIL "<<e.what()<<'\n';}
        }
    }else throw std::runtime_error("mode");
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
