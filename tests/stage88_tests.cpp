#include "heif_direct.hpp"
#include "image_decode.hpp"
#include "raw_jpeg.hpp"
#include "thumbnail_decode.hpp"
#include "vvc.hpp"
#include <iostream>
#include <string_view>
#include <stdexcept>

namespace {
using namespace cpv;
using B=std::vector<std::uint8_t>;
void check(bool v){if(!v)throw std::runtime_error("Stage 88 image mismatch");}
template<class F> void reject(F f){
    try{f();}catch(const std::runtime_error&){return;}
    throw std::runtime_error("Unexpected decode");
}
void put(B& dst,unsigned n,unsigned count=4){
    while(count--)dst.push_back(std::uint8_t(n>>(8*count)));
}
void add(B& dst,const B& b){dst.insert(dst.end(),b.begin(),b.end());}
B hex(std::string_view s){
    B b;
    auto nib=[](char v){return v>='a'?v-'a'+10:v-'0';};
    check(!(s.size()%2));
    for(size_t i=0;i<s.size();i+=2)b.push_back(std::uint8_t(nib(s[i])*16+nib(s[i+1])));
    return b;
}
B box(std::string_view name,const B& data,int version=-1){
    B out;
    put(out,unsigned(data.size())+(version<0?8:12));
    out.insert(out.end(),name.begin(),name.end());
    if(version>=0)put(out,unsigned(version)<<24);
    add(out,data);return out;
}
struct Vector {
    unsigned size,depth,chroma;
    std::string_view sps,pps,slice;
    std::uint64_t expected;
};
constexpr Vector vectors[]{
#include "stage88_vvc.inc"
};
B wrap(const Vector& v,B slice){
    B config{0,0,0,0,255,0,std::uint8_t(16+v.chroma),std::uint8_t(31+32*(v.depth-8)),1,2,64,128,0};
    put(config,v.size,2);put(config,v.size,2);put(config,0,2);config.push_back(2);
    for(auto b:{hex(v.sps),hex(v.pps)}){
        config.push_back(std::uint8_t(128+(b[1]>>3)));put(config,1,2);
        put(config,unsigned(b.size()),2);add(config,b);
    }
    B sample;put(sample,unsigned(slice.size()));add(sample,slice);
    auto head=[&](unsigned offset){
        B out=box("ftyp",{'v','v','i','c',0,0,0,0,'m','i','f','1','v','v','i','c'});
        B handler{0,0,0,0,'p','i','c','t'};handler.resize(21);
        B meta=box("hdlr",handler,0);
        add(meta,box("pitm",{0,1},0));
        B loc{68,0,0,1,0,1,0,0,0,1};put(loc,offset);put(loc,unsigned(sample.size()));
        add(meta,box("iloc",loc,0));
        B entry{0,1};add(entry,box("infe",{0,1,0,0,'v','v','c','1','i','m','g',0},2));
        add(meta,box("iinf",entry,0));
        B props=box("vvcC",config),size,depths(1+2*v.chroma,std::uint8_t(v.depth));
        depths.insert(depths.begin(),std::uint8_t(depths.size()));
        put(size,v.size);put(size,v.size);add(props,box("ispe",size,0));add(props,box("pixi",depths,0));
        B property=box("ipco",props);add(property,box("ipma",{0,0,0,1,0,1,3,129,2,3},0));
        add(meta,box("iprp",property));add(out,box("meta",meta,0));return out;
    };
    B out=head(unsigned(head(0).size())+8);add(out,box("mdat",sample));return out;
}
void vvc(){
    for(const auto& v:vectors){
        auto slice=hex(v.slice);
        auto file=wrap(v,slice);
        auto limit=v.size*v.size;
        reject([&]{decode_vvc_intra(file,limit-1);});
        auto pic=decode_vvc_intra(file,limit);
        check(pic.bit_depth==v.depth&&pic.chroma==v.chroma);
        std::uint64_t hash=0;
        for(const auto& plane:pic.planes)for(auto sample:plane.samples)hash=131*hash+sample;
        check(hash==v.expected);
        bool preview=true;
        auto image=decode_for_viewer(file,preview);
        check(!preview&&image.width==v.size&&image.height==v.size);
        auto icon=decode_thumbnail(file,16);
        check(icon.info.path=="vvic-primary"&&icon.bitmap.width==16&&icon.bitmap.height==16);
        // Preserve valid container lengths. The entropy reader itself
        // must reject a missing end, trailing garbage or a missing IDR.
        slice.push_back(42);
        reject([&]{decode_vvc_intra(wrap(v,slice),limit);});
        slice.resize(slice.size()-2);
        reject([&]{decode_vvc_intra(wrap(v,slice),limit);});
        slice=hex(v.slice);slice[1]=1;
        reject([&]{decode_vvc_intra(wrap(v,slice),limit);});
    }
}
void padding(){
    B b{255,216,255,196,0,20,0,1};
    b.insert(b.end(),15,0);b.push_back(1);
    b.insert(b.end(),{255,195,0,11,16,0,2,0,3,1,1,17,0,255,218,0,8,1,1,0,6,0,0,85,95,255,217});
    auto decode=[&](unsigned pad){
        return raw::lossless_jpeg(b,3,2,16,false,0,false,0,false,false,false,{.padding=pad});
    };
    auto ref=decode(0);check(ref.size()==6&&ref[0]==32769&&ref[5]==32772);
    auto end=b.size();
    b.insert(b.end(),{0,255,217,1});
    check(decode(4)==ref);reject([&]{decode(3);});
    b[end-1]=0;reject([&]{decode(511);});
}
}
int main()try{
    padding();vvc();
    std::cout<<"Stage 88 sensor padding and "<<std::size(vectors)<<" VVC pictures passed\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
