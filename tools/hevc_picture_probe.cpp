#include "hevc_picture.hpp"
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string_view>
namespace {
using B=std::vector<std::uint8_t>;
using namespace cpv;
void dump(std::ostream& o,unsigned id,const HevcPicture& p){
    const auto& s=p.sps.core.prefix;
    o<<id<<' '<<p.vps.prefix.id<<' '<<s.id<<' '<<p.pps.id<<' '<<s.width<<' '<<s.height<<' '<<s.display_width<<' '<<s.display_height<<' '<<s.luma_depth<<' '<<s.chroma_depth<<' '<<s.chroma<<' '<<p.ctb_width<<' '<<p.ctb_height<<' '<<p.slices.size()<<'\n';
    for(const auto& x:p.slices){
        const auto& h=x.header;
        o<<unsigned(x.nal.type)<<' '<<h.address<<' '<<x.first_ctb_ts<<' '<<x.end_ctb_ts<<' '<<h.qp<<' '<<h.data_rbsp_offset<<' '<<h.data_ebsp_offset<<' '<<x.nal.rbsp.size()<<' '<<h.entry_sizes_ebsp.size()<<'\n';
    }
}
unsigned u32(const B& b,std::size_t& p){if(p>b.size()||b.size()-p<4)throw std::runtime_error("fixture length");unsigned v=0;for(int i=0;i<4;++i)v=(v<<8)|b[p++];return v;}
}
int main(int argc,char** argv){try{
    if(argc!=3)throw std::runtime_error("usage: hevc_picture_probe heif|fixture input");
    std::ifstream in(argv[2],std::ios::binary|std::ios::ate);if(!in)throw std::runtime_error("open");
    const auto n=in.tellg();if(n<0||n>std::streamoff(64u*1024u*1024u))throw std::runtime_error("size");
    B b(static_cast<std::size_t>(n));in.seekg(0);
    if(!b.empty()&&!in.read(reinterpret_cast<char*>(b.data()),static_cast<std::streamsize>(b.size())))throw std::runtime_error("read");
    std::ostringstream out;
    if(std::string_view(argv[1])=="heif"){
        auto h=parse_heif_typed(b);
        unsigned count=0;
        for(const auto& i:h.graph.items.items)if(i.type==fourcc('h','v','c','1')){
            const HevcConfig* c=nullptr;
            for(const auto& a:h.graph.associations)if(a.item_id==i.id&&a.property_index){
                if(auto* cfg=std::get_if<HevcConfig>(&h.values[a.property_index-1])){if(c)throw std::runtime_error("duplicate config");c=cfg;}
            }
            if(!c)throw std::runtime_error("missing config");
            dump(out,i.id,parse_hevc_picture(b,i,*c));++count;
        }
        if(!count)throw std::runtime_error("no coded picture");
    }else if(std::string_view(argv[1])=="fixture"){
        if(b.empty())throw std::runtime_error("fixture empty");
        HevcConfig c;c.length_bytes=4;std::size_t p=1;
        for(unsigned j=0;j<b[0];++j){
            const auto k=u32(b,p);
            if(k<2||k>b.size()-p)throw std::runtime_error("fixture config range");
            HevcNalArray a;a.type=(b[p]>>1)&63;a.units.push_back({p,k});c.arrays.push_back(std::move(a));p+=k;
        }
        HeifItem i;i.id=7;i.type=fourcc('h','v','c','1');i.located=true;i.total_size=b.size()-p;
        // Split every sample byte to exercise the existing segmented reader.
        for(;p<b.size();++p)i.extents.push_back({p,1});
        dump(out,i.id,parse_hevc_picture(b,i,c));
    }else throw std::runtime_error("mode");
    std::cout<<out.str();return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
