#include "avc.hpp"
#include "av1_inter.hpp"
#include "benchmark_encode.hpp"
#include "decode_policy.hpp"
#include "heif_alpha.hpp"
#include "jxl_internal.hpp"
#include "thumbnail_core.hpp"
#include "vvc.hpp"
#include <fstream>
#include <iostream>
#include <iterator>
#include <string_view>

namespace {
using namespace cpv;
using B=std::vector<std::uint8_t>;
void check(bool ok,const char* where){if(!ok)throw std::runtime_error(where);}
template<class F> void reject(F fn){
    try{fn();}catch(const std::exception&){return;}
    throw std::runtime_error("Invalid image accepted");
}
B hex(std::string_view text){
    B result;
    auto digit=[](char c){return c>='a'?c-'a'+10:c-'0';};
    for(size_t i=0;i<text.size();i+=2)result.push_back(std::uint8_t(digit(text[i])*16+digit(text[i+1])));
    return result;
}
// Four synthetic YUV frames per sequence. The digests are over independently
// reconstructed Y, Cb and Cr, including the in-loop deblocking filter.
void sequence(unsigned w,unsigned h,const B& config,
              std::initializer_list<std::pair<B,std::uint64_t>> frames){
    AvcReference ref;
    for(const auto& [bytes,expected]:frames){
        auto truncated=bytes;truncated.pop_back();
        reject([&]{decode_avc_picture(&ref,config,truncated,w,h,w*h);});
        auto picture=decode_avc_picture(&ref,config,bytes,w,h,w*h);
        std::uint64_t hash=14695981039346656037ull;
        for(auto& plane:picture.planes)for(auto sample:plane.samples)
            hash=(hash^sample)*1099511628211ull;
        check(hash==expected,"AVC weighted prediction or inverse transform");
    }
}
void avc(){
#include "stage87_avc.inc"
}
void av1(){
    const B hidden{18,0,10,9,0,0,0,2,39,238,109,124,213,50,12,8,0,255,32,0,0,65,232,194,86,96,128};
    reject([&]{Av1Video{}.decode(hidden);});
    Av1Video stream;
    check(!stream.decode_timed(hidden),"AV1 hidden key exposed");
    auto frame=stream.decode_timed(B{26,1,136});
    check(frame&&frame->raster.planes[0].samples==std::vector<std::uint16_t>(768,35),"AV1 split display");
    reject([&]{stream.decode_timed(B{26,1,136});});
    reject([&]{stream.decode_timed(B{18,0});});
}
void heif(){
    HeifTyped h;
    auto& g=h.graph;
    g.items.primary_id=1;
    g.properties.resize(3);
    g.properties[2].type=fourcc('r','r','e','f');g.properties[2].payload_size=12;
    h.values={HevcConfig{},HeifSpatial{32,32},std::monostate{}};
    for(unsigned id:{1,2,3}){
        HeifItem item;
        item.id=id;item.located=true;item.type=fourcc('h','v','c','1');
        g.items.items.push_back(item);
        g.associations.push_back({id,1,true});
        g.associations.push_back({id,2,false});
        if(id<3){
            g.references.push_back({fourcc('p','r','e','d'),id,{id+1}});
            g.associations.push_back({id,3,true});
        }
    }
    const B rref{0,0,0,0,0,0,0,1,'p','r','e','d'};
    auto corrupt=h;
    corrupt.graph.references.back().to={1};
    reject([&]{select_heif_prediction_poster(corrupt,rref);});
    corrupt=h;corrupt.graph.references.front().to={2,3};
    reject([&]{select_heif_prediction_poster(corrupt,rref);});
    corrupt=h;corrupt.graph.associations[5].essential=false;
    reject([&]{select_heif_prediction_poster(corrupt,rref);});
    check(select_heif_prediction_poster(h,rref)&&g.items.primary_id==3,"HEIF prediction chain");
}
void jxl_test(){
    bench::encode::Source input{769,519,bench::Scene::landscape,{}};
    const auto data=bench::encode::jxl(input,true);
    auto image=decode_jxl(data);
    {
        ScopedDecodePolicy scalar({true,true});
        check(decode_jxl(data).pixels==image.pixels,"JPEG XL edge groups");
    }
    for(unsigned bits:{8,10,12,16})for(bool gray:{false,true}){
        JxlInfo info;
        info.width=257;info.height=263;info.xyb=false;info.depth=bits;info.transfer=1;info.gray=gray;
        jxl::Planes planes(gray?1:3);
        for(auto& p:planes){
            p.w=info.width;p.h=info.height;p.allocate();
            for(unsigned i=0;i<p.data.size();++i)
                p.data[i]=int((i*17+(&p-&planes[0])*73)%((1u<<bits)+12))-6;
        }
        auto converted=jxl::colorDisplay(info,planes,{});
        ScopedDecodePolicy scalar({true,true});
        check(jxl::colorDisplay(info,planes,{}).pixels==converted.pixels,"JPEG XL integer transfer");
    }
    int channels[4][19]{};
    for(int k=0;k<4;++k)for(int i=0;i<19;++i)channels[k][i]=17*i-6*k;
    B packed(76),other(76);
    auto write=[&](B& b){jxl::interleave8(b.data(),19,channels[0],channels[1],channels[2],channels[3]);};
    write(packed);
    ScopedDecodePolicy scalar({true,true});write(other);
    check(packed==other,"JPEG XL straight alpha");
}
void reductions(){
    for(unsigned width:{1602,1603,1501,4095}){
        const unsigned height=width==1602?1002:width==1603?1001:width==1501?999:4095;
        const unsigned edge=width==1602?801:width==1501?961:256;
        Image image{width,height,{}};
        image.pixels.resize(std::size_t(width)*height*4);
        ThumbnailLimits limits;
        for(size_t i=0;i<image.pixels.size();++i)
            image.pixels[i]=std::uint8_t((i&3)==3?255:i*13+i/19);
        for(bool transparent:{false,true}){
            if(transparent)for(size_t i=3;i<image.pixels.size();i+=4*129)
                image.pixels[i]=std::uint8_t(i>>4);
            auto a=make_thumbnail(image,edge,1,limits);
            ScopedDecodePolicy scalar({true,true});
            auto b=make_thumbnail(image,edge,1,limits);
            check(a.pixels==b.pixels&&a.has_alpha==b.has_alpha,"Exact thumbnail area alpha");
        }
    }
}
void vvc(const char* path){
    std::ifstream file(path,std::ios::binary);
    B bytes(std::istreambuf_iterator<char>(file),{});
    check(bytes.size()==666,"VVC fixture length");
    const auto s=inspect_vvc_still(bytes);
    check(s.width==32&&s.height==32&&s.depth==8&&s.chroma==1&&s.profile==1&&s.level==16&&s.slices==1,
          "VVC still parameters");
    for(size_t i=0;i<bytes.size();++i)reject([&]{inspect_vvc_still(std::span(bytes).first(i));});
    for(unsigned i:{0xb8,0xcf,0x16f,0x19b,0x1ce,0x1e0}){
        bytes[i]^=1;
        reject([&]{inspect_vvc_still(bytes);});
        bytes[i]^=1;
    }
}
}
int main(int argc,char** argv)try{
    if(argc==2)vvc(argv[1]);
    avc();av1();heif();jxl_test();reductions();
    std::cout<<"Stage 87 images passed\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
