#include "heif_typed.hpp"
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <algorithm>
namespace {
using Bytes=std::span<const std::uint8_t>;
using namespace cpv;
template<class T>const T* get(const HeifTyped& h,std::uint32_t id){
    const T* out=nullptr;
    for(const auto& a:h.graph.associations)if(a.item_id==id&&a.property_index){
        if(auto* p=std::get_if<T>(&h.values[a.property_index-1])){
            if(out)throw std::runtime_error("duplicate typed property");out=p;
        }
    }
    return out;
}
// Read across ordered iloc extents without copying compressed payloads.
struct Stream{
    Bytes bytes;const HeifItem& item;std::size_t ix{},pos{},left;
    unsigned read(){
        if(!left)throw std::runtime_error("NAL stream truncated");
        while(pos==item.extents[ix].size){++ix;pos=0;}
        const auto& e=item.extents[ix];--left;return bytes[e.offset+pos++];
    }
    void skip(std::size_t n){
        if(n>left)throw std::runtime_error("NAL payload range");
        left-=n;
        while(n){while(pos==item.extents[ix].size){++ix;pos=0;}
            const auto take=std::min(n,item.extents[ix].size-pos);pos+=take;n-=take;}
    }
};
void check_stream(Bytes b,const HeifItem& item,const HevcConfig& c){
    bool vcl=false;unsigned count=0;Stream s{b,item,0,0,item.total_size};
    while(s.left){
        if(++count>65536)throw std::runtime_error("sample NAL count");
        std::uint32_t n=0;for(unsigned k=0;k<c.length_bytes;++k)n=(n<<8)|s.read();
        if(n<2||n>s.left)throw std::runtime_error("sample NAL length");
        auto x=s.read(),y=s.read();if((x&128)||!(y&7))throw std::runtime_error("sample NAL header");
        vcl|=((x>>1)&63)<32;s.skip(n-2);
    }
    if(!vcl)throw std::runtime_error("sample has no VCL");
}
}
int main(int argc,char** argv){try{
    if(argc!=2)throw std::runtime_error("usage: heif_real_probe input");
    std::ifstream in(argv[1],std::ios::binary|std::ios::ate);
    if(!in)throw std::runtime_error("open");
    const auto n=in.tellg();if(n<0||n>std::streamoff(256u*1024u*1024u))throw std::runtime_error("size");
    std::vector<std::uint8_t> b(static_cast<std::size_t>(n));in.seekg(0);
    if(!b.empty()&&!in.read(reinterpret_cast<char*>(b.data()),static_cast<std::streamsize>(b.size())))throw std::runtime_error("read");
    const auto h=cpv::parse_heif_typed(b);auto id=h.graph.items.primary_id;
    const auto* main=h.graph.items.find(id);
    const auto* s=get<cpv::HeifSpatial>(h,id);const auto* c=get<cpv::HevcConfig>(h,id);
    if(!main||main->type!=cpv::fourcc('h','v','c','1')||!s||!c)throw std::runtime_error("primary direct HEVC required for this corpus");
    unsigned coded=0;
    for(const auto& i:h.graph.items.items)if(i.type==cpv::fourcc('h','v','c','1')){
        const auto* cfg=get<cpv::HevcConfig>(h,i.id);
        if(!i.located||!cfg)throw std::runtime_error("missing coded item configuration");
        unsigned mask=0;for(const auto& a:cfg->arrays)if(a.type>=32&&a.type<=34&&!a.units.empty())mask|=1u<<(a.type-32);
        if(mask!=7)throw std::runtime_error("missing VPS/SPS/PPS arrays");
        check_stream(b,i,*cfg);++coded;
    }
    bool alpha=false;
    for(const auto& r:h.graph.references)if(r.type==cpv::fourcc('a','u','x','l')&&std::find(r.to.begin(),r.to.end(),id)!=r.to.end()){
        const auto* aux=get<cpv::HeifAux>(h,r.from);
        if(aux&&(aux->type=="urn:mpeg:hevc:2015:auxid:1"||aux->type=="urn:mpeg:mpegB:cicp:systems:auxiliary:alpha"))alpha=true;
    }
    std::cout<<id<<' '<<s->width<<' '<<s->height<<' '<<unsigned(c->luma_depth)<<' '<<unsigned(c->chroma_depth)<<' '<<alpha<<' '<<coded<<'\n';
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
