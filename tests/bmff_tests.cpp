#include "bmff.hpp"
#include <iostream>
#include <stdexcept>
namespace {
using B=std::vector<std::uint8_t>;
void check(bool v){if(!v)throw std::runtime_error("BMFF assertion");}
void be(B& b,std::uint64_t v,unsigned n){for(unsigned i=n;i>0;--i)b.push_back(static_cast<std::uint8_t>(v>>(8*(i-1))));}
void append(B& b,const B& v){b.insert(b.end(),v.begin(),v.end());}
B box(const char* t,const B& data,unsigned mode=0){
    B b;be(b,mode==1?1:mode==2?0:8+data.size(),4);b.insert(b.end(),t,t+4);
    if(mode==1)be(b,16+data.size(),8);append(b,data);return b;
}
B ftyp(const char* t){B d(t,t+4);be(d,7,4);d.insert(d.end(),{'m','i','f','1'});return box("ftyp",d);}
}
int main(){try{
    B b=ftyp("heic");B children{0,0,0,0};append(children,box("pitm",{0,0,0,0,0,1}));
    append(children,box("iprp",{},1));append(b,box("meta",children,1));
    B uuid(16,7);uuid.push_back(42);append(b,box("uuid",uuid));append(b,box("mdat",{1,2,3},2));
    auto f=cpv::parse_bmff(b);
    check(f.heif_brand&&f.hevc_brand&&!f.av1_brand&&!f.sequence_brand&&f.minor_version==7);
    check(f.top.size()==4&&f.meta_children.size()==2&&f.meta_children[0].payload_size==6);
    check(f.top[2].user_type&&(*f.top[2].user_type)[15]==7&&f.top[2].payload_size==1);
    check(f.top.back().payload_size==3&&f.top.back().offset+f.top.back().size==b.size());
    check(cpv::parse_bmff(ftyp("avis")).av1_brand&&cpv::parse_bmff(ftyp("avis")).sequence_brand);
    check(!cpv::parse_bmff(box("ftyp",B{'i','s','o','m',0,0,0,0})).heif_brand);
    unsigned rejected=0;auto bad=b;bad.pop_back(); // size-zero mdat remains legal; test truncation of fixed boxes instead
    B trunc=ftyp("heic");trunc.pop_back();
    B nested=ftyp("heic");B c{0,0,0,0};append(c,box("free",{},2));append(nested,box("meta",c));
    B duplicate=ftyp("heic");append(duplicate,ftyp("heix"));
    B overflow=ftyp("heic");append(overflow,B{0,0,0,1,'f','r','e','e',255,255,255,255,255,255,255,255});
    B many=ftyp("heic");for(unsigned i=0;i<65536;++i)append(many,box("free",{}));
    for(const auto& v:{B{},trunc,nested,duplicate,overflow,many,box("uuid",{}),box("free",{})}){
        try{(void)cpv::parse_bmff(v);}catch(const std::runtime_error&){++rejected;}
    }
    check(rejected==8);
    std::cout<<"BMFF native: extended sizes, UUID, brand separation, meta ranges, 8 malformed/budget rejected PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
