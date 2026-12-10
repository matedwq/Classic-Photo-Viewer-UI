#include "hevc_nal.hpp"
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
namespace {
void print(std::ostream& o,unsigned id,unsigned group,const cpv::HevcNal& n){
    static constexpr char hex[]="0123456789abcdef";
    o<<id<<' '<<group<<' '<<unsigned(n.type)<<' '<<unsigned(n.layer_id)<<' '<<unsigned(n.temporal_id)<<' '<<n.prevention_offsets.size();
    for(auto p:n.prevention_offsets)o<<' '<<p;
    o<<' ';if(n.rbsp.empty())o<<'-';
    else for(auto b:n.rbsp)o<<hex[b>>4]<<hex[b&15];
    o<<'\n';
}
}
int main(int argc,char** argv){try{
    if(argc!=3)throw std::runtime_error("usage: hevc_nal_probe nal|heif input");
    std::ifstream in(argv[2],std::ios::binary|std::ios::ate);
    if(!in)throw std::runtime_error("open");auto n=in.tellg();
    if(n<0||n>std::streamoff(16u*1024u*1024u))throw std::runtime_error("probe size");
    std::vector<std::uint8_t> b(static_cast<std::size_t>(n));in.seekg(0);
    if(!b.empty()&&!in.read(reinterpret_cast<char*>(b.data()),static_cast<std::streamsize>(b.size())))throw std::runtime_error("read");
    std::ostringstream out;
    if(std::string_view(argv[1])=="nal")print(out,0,0,cpv::decode_hevc_nal(b));
    else if(std::string_view(argv[1])=="heif"){
        auto h=cpv::parse_heif_typed(b);
        for(const auto& i:h.graph.items.items)if(i.type==cpv::fourcc('h','v','c','1')){
            const cpv::HevcConfig* c=nullptr;
            for(const auto& a:h.graph.associations)if(a.item_id==i.id&&a.property_index){
                if(auto* cfg=std::get_if<cpv::HevcConfig>(&h.values[a.property_index-1])){
                    if(c)throw std::runtime_error("duplicate config");c=cfg;
                }
            }
            if(!c)throw std::runtime_error("missing config");
            for(const auto& a:c->arrays)for(const auto& u:a.units)
                print(out,i.id,0,cpv::decode_hevc_nal(std::span<const std::uint8_t>(b).subspan(u.offset,u.size)));
            cpv::visit_hevc_sample(b,i,c->length_bytes,[&](cpv::HevcNal&& v){print(out,i.id,1,v);});
        }
    }else throw std::runtime_error("probe mode");
    std::cout<<out.str();return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
