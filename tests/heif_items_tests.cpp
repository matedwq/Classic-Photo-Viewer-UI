#include "heif_items.hpp"
#include <iostream>
#include <stdexcept>
namespace {
using B=std::vector<std::uint8_t>;
void check(bool ok){if(!ok)throw std::runtime_error("HEIF items assertion");}
void append(B& a,const B& b){a.insert(a.end(),b.begin(),b.end());}
void be(B& b,unsigned v,unsigned n){for(unsigned i=n;i>0;--i)b.push_back(static_cast<std::uint8_t>(v>>(8*(i-1))));}
B box(const char* t,const B& d){B b;be(b,unsigned(d.size()+8),4);b.insert(b.end(),t,t+4);append(b,d);return b;}
B fixture(unsigned method=1,unsigned length=3,unsigned flags=0){
    B f=box("ftyp",B{'h','e','i','c',0,0,0,0,'m','i','f','1'});
    B meta{0,0,0,0};append(meta,box("pitm",{0,0,0,0,0,7}));
    B iinf{0,0,0,0,0,1};
    append(iinf,box("infe",{2,0,0,static_cast<std::uint8_t>(flags),0,7,0,0,'h','v','c','1','a',0}));
    append(meta,box("iinf",iinf));
    B iloc{1,0,0,0,0x44,0,0,1,0,7,0,static_cast<std::uint8_t>(method),0,0,0,2};
    be(iloc,1,4);be(iloc,length,4);be(iloc,0,4);be(iloc,1,4);
    append(meta,box("iloc",iloc));append(meta,box("idat",{11,22,33,44,55}));append(f,box("meta",meta));return f;
}
}
int main(){try{
    auto bytes=fixture();auto h=cpv::parse_heif_items(bytes);
    auto* i=h.find(7);check(h.primary_id==7&&i&&i->type==cpv::fourcc('h','v','c','1')&&i->name=="a"&&i->located&&i->method==1&&i->total_size==4&&i->extents.size()==2&&!h.find(99));
    check(bytes[i->extents[0].offset]==22&&bytes[i->extents[1].offset]==11);
    unsigned rejected=0;for(const auto& b:{fixture(2),fixture(1,99),fixture(1,0),fixture(1,3,1),B{}}){
        try{(void)cpv::parse_heif_items(b);}catch(const std::runtime_error&){++rejected;}
    }
    check(rejected==5);std::cout<<"HEIF items: primary lookup, ordered extents, name and 5 invalid cases PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
