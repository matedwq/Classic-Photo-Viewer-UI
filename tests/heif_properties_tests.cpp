#include "heif_properties.hpp"
#include <iostream>
#include <stdexcept>
namespace{
using B=std::vector<std::uint8_t>;
void check(bool b){if(!b)throw std::runtime_error("HEIF properties assertion");}
void append(B& a,const B& b){a.insert(a.end(),b.begin(),b.end());}
void be(B& b,unsigned v,unsigned n){for(unsigned i=n;i>0;--i)b.push_back(static_cast<std::uint8_t>(v>>(8*(i-1))));}
B box(const char* t,const B& d){B b;be(b,unsigned(d.size()+8),4);b.insert(b.end(),t,t+4);append(b,d);return b;}
B fixture(unsigned assoc=0x81,unsigned target=7){
    B f=box("ftyp",{'h','e','i','c',0,0,0,0,'m','i','f','1'});
    B meta{0,0,0,0};append(meta,box("pitm",{0,0,0,0,0,7}));
    B iinf{0,0,0,0,0,1};append(iinf,box("infe",{2,0,0,0,0,7,0,0,'h','v','c','1','a',0}));
    append(meta,box("iinf",iinf));
    B iloc{1,0,0,0,0x44,0,0,1,0,7,0,1,0,0,0,1};
    be(iloc,0,4);be(iloc,1,4);append(meta,box("iloc",iloc));append(meta,box("idat",{42}));
    B iprp=box("ipco",box("zzzz",{1,2,3}));
    append(iprp,box("ipma",{0,0,0,0,0,0,0,1,0,7,2,static_cast<std::uint8_t>(assoc),0}));
    append(meta,box("iprp",iprp));
    B ref{0,0,0,0};append(ref,box("test",{0,7,0,1,0,static_cast<std::uint8_t>(target)}));
    append(meta,box("iref",ref));append(f,box("meta",meta));return f;
}
}
int main(){try{
    const auto b=fixture();const auto p=cpv::parse_heif_properties(b);
    check(p.properties.size()==1&&p.properties[0].type==cpv::fourcc('z','z','z','z')&&b[p.properties[0].payload_offset]==1);
    check(p.associations.size()==2&&p.associations[0].essential&&p.associations[0].property_index==1&&!p.associations[1].essential&&p.associations[1].property_index==0);
    check(p.references.size()==1&&p.references[0].from==7&&p.references[0].to==std::vector<std::uint32_t>{7});
    unsigned rejected=0;for(const auto& v:{fixture(0x82),fixture(0x80),fixture(0x81,8),B{}}){
        try{(void)cpv::parse_heif_properties(v);}catch(const std::runtime_error&){++rejected;}
    }
    check(rejected==4);std::cout<<"HEIF property index: unknown essential preserved, zero slot, ordered references, 4 invalid rejected PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
