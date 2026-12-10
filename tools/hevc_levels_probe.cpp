#include "hevc_levels.hpp"
#include "hevc_substreams.hpp"
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
namespace {
void dump(const cpv::HevcResidual& v,std::size_t bits){
    std::cout<<v.last.component<<' '<<v.last.log2_size<<' '<<unsigned(v.last.scan)<<' '<<v.last.scan_index<<' '
             <<v.groups<<' '<<v.nonzero<<' '<<v.hidden_signs<<' '<<bits;
    for(int k:v.coefficients)std::cout<<' '<<k;
    std::cout<<'\n';
}
}
int main(int argc,char** argv){try{
    using namespace cpv;
    if(argc==2&&std::string(argv[1])=="fixture"){
        int qp;unsigned log,comp,mode,hide;std::string hex;
        if(!(std::cin>>qp>>log>>comp>>mode>>hide>>hex)||hide>1||hex.size()%2||hex.size()>65536)throw std::runtime_error("fixture");
        auto digit=[](char v)->unsigned{if(v>='0'&&v<='9')return v-'0';if(v>='a'&&v<='f')return v-'a'+10;throw std::runtime_error("hex");};
        std::vector<std::uint8_t> data;
        for(std::size_t i=0;i<hex.size();i+=2)data.push_back(static_cast<std::uint8_t>(digit(hex[i])*16+digit(hex[i+1])));
        HevcCabac a(data);auto l=init_hevc_last_contexts(qp);auto s=init_hevc_significance_contexts(qp);auto c=init_hevc_level_contexts(qp);
        auto v=read_hevc_residual(a,l,s,c,log,comp,hevc_intra_scan(log,mode),hide!=0);
        auto bits=a.bits_read();if(!a.terminate())throw std::runtime_error("fixture termination");
        dump(v,bits);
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
            std::size_t bits=0;auto x=inspect_hevc_first_residual(p,bits);
            if(x){std::cout<<i.id<<" RESIDUAL ";dump(*x,bits);}
            else std::cout<<i.id<<" ZERO "<<bits<<'\n';
        }
    }else throw std::runtime_error("mode");
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
