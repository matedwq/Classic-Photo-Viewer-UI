#include "hevc_substreams.hpp"
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string_view>
namespace{
using namespace cpv;
using B=std::vector<std::uint8_t>;
unsigned u32(const B& b,std::size_t& p){if(p>b.size()||b.size()-p<4)throw std::runtime_error("fixture field");unsigned v=0;for(int i=0;i<4;++i)v=(v<<8)|b[p++];return v;}
void dump(std::ostream& o,const HevcNal& n,const HevcIdrSlice& h){
    auto a=map_hevc_substreams(n,h);o<<a.size();
    for(auto x:a)o<<' '<<x.ebsp_offset<<' '<<x.ebsp_size<<' '<<x.rbsp_offset<<' '<<x.rbsp_size;
    o<<'\n';
}
}
int main(int argc,char** argv){try{
    if(argc!=3)throw std::runtime_error("usage: hevc_substreams_probe heif|fixture input");
    std::ifstream in(argv[2],std::ios::binary|std::ios::ate);if(!in)throw std::runtime_error("open");
    auto size=in.tellg();if(size<0||size>std::streamoff(64u*1024u*1024u))throw std::runtime_error("size");
    B b(static_cast<std::size_t>(size));in.seekg(0);
    if(!b.empty()&&!in.read(reinterpret_cast<char*>(b.data()),static_cast<std::streamsize>(b.size())))throw std::runtime_error("read");
    std::ostringstream out;
    if(std::string_view(argv[1])=="fixture"){
        std::size_t p=0;HevcIdrSlice h;h.data_rbsp_offset=u32(b,p);h.data_ebsp_offset=u32(b,p);auto count=u32(b,p);
        if(count>65535)throw std::runtime_error("fixture count");
        for(unsigned i=0;i<count;++i)h.entry_sizes_ebsp.push_back(u32(b,p));
        auto n=decode_hevc_nal(std::span<const std::uint8_t>(b).subspan(p));dump(out,n,h);
    }else if(std::string_view(argv[1])=="heif"){
        auto h=parse_heif_typed(b);unsigned count=0;
        for(const auto& i:h.graph.items.items)if(i.type==fourcc('h','v','c','1')){
            const HevcConfig* c=nullptr;
            for(const auto& a:h.graph.associations)if(a.item_id==i.id&&a.property_index){
                if(auto* cfg=std::get_if<HevcConfig>(&h.values[a.property_index-1])){if(c)throw std::runtime_error("duplicate config");c=cfg;}
            }
            if(!c)throw std::runtime_error("missing config");
            auto p=parse_hevc_picture(b,i,*c);auto s=inspect_hevc_scope(p);const auto& x=p.sps.core.prefix;
            out<<i.id<<' '<<x.ptl.general.idc<<' '<<x.chroma<<' '<<x.luma_depth<<' '<<x.chroma_depth<<' '<<unsigned(s.sample)<<' '<<s.deferred_flags<<' '<<s.initial_candidate()<<' '<<p.slices.size()<<'\n';
            for(const auto& z:p.slices)dump(out,z.nal,z.header);
            ++count;
        }
        if(!count)throw std::runtime_error("no coded pictures");
    }else throw std::runtime_error("mode");
    std::cout<<out.str();return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
