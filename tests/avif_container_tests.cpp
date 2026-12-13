#include "avif_container.hpp"
#include <iostream>
#include <stdexcept>
namespace {
using B=std::vector<std::uint8_t>;
void check(bool b){if(!b)throw std::runtime_error("AVIF assertion");}
void append(B& a,const B& b){a.insert(a.end(),b.begin(),b.end());}
void be(B& b,unsigned v,unsigned n){for(unsigned i=n;i>0;--i)b.push_back(static_cast<std::uint8_t>(v>>(8*(i-1))));}
B box(const char* t,const B& d){B b;be(b,unsigned(d.size()+8),4);b.insert(b.end(),t,t+4);append(b,d);return b;}
B config(){return {0x81,0,0x0c,0};}
B sample(){return {0x0a,1,0xaa,0x32,2,0xbb,0xcc};} // framing only, not a decodable image
struct Options {
    B cfg=config(),data=sample(),pixi={0,0,0,0,3,8,8,8};
    bool mdat=false,unknown_essential=false,duplicate=false,missing_config=false,sequence=false,wrong_type=false,overrun=false;
};
B fixture(const Options& o={}){
    B f=box("ftyp",B{'a','v','i',static_cast<std::uint8_t>(o.sequence?'s':'f'),0,0,0,0,'m','i','f','1'});
    B physical(o.data.rbegin(),o.data.rend());
    const auto origin=o.mdat?static_cast<unsigned>(f.size()+8):0u;
    if(o.mdat)append(f,box("mdat",physical));
    B meta{0,0,0,0};append(meta,box("pitm",{0,0,0,0,0,7}));
    B iinf{0,0,0,0,0,1};
    append(iinf,box("infe",{2,0,0,0,0,7,0,0,'a','v','0',static_cast<std::uint8_t>(o.wrong_type?'2':'1'),0}));
    append(meta,box("iinf",iinf));
    // Reverse physical byte order: each declared one-byte extent must be assembled in logical order.
    B loc{1,0,0,0,0x44,0,0,1,0,7,0,static_cast<std::uint8_t>(o.mdat?0:1),0,0};
    be(loc,static_cast<unsigned>(o.data.size()),2);
    for(std::size_t i=0;i<o.data.size();++i){
        be(loc,origin+static_cast<unsigned>(o.data.size()-1-i),4);be(loc,(o.overrun&&i==0)?999999u:1u,4);
    }
    append(meta,box("iloc",loc));if(!o.mdat)append(meta,box("idat",physical));
    B ipco;append(ipco,box("ispe",{0,0,0,0,0,0,0,33,0,0,0,17}));append(ipco,box("av1C",o.cfg));
    append(ipco,box("pixi",o.pixi));append(ipco,box("colr",{'n','c','l','x',0,1,0,13,0,6,128}));
    append(ipco,box("irot",{1}));append(ipco,box("zzzz",{7}));append(ipco,box("av1C",o.cfg));
    B iprp=box("ipco",ipco);
    B associations{0x81,0x83,4,5,static_cast<std::uint8_t>(o.unknown_essential?0x86:6)};
    if(!o.missing_config)associations.push_back(0x82);
    if(o.duplicate)associations.push_back(0x87);
    B ipma{0,0,0,0,0,0,0,1,0,7,static_cast<std::uint8_t>(associations.size())};
    append(ipma,associations);append(iprp,box("ipma",ipma));append(meta,box("iprp",iprp));append(f,box("meta",meta));return f;
}
template<class F> void invalid(F f){try{f();}catch(const cpv::AvifUnsupported&){throw std::runtime_error("expected invalid, got unsupported");}catch(const std::runtime_error&){return;}throw std::runtime_error("invalid accepted");}
template<class F> void unsupported(F f){try{f();}catch(const cpv::AvifUnsupported&){return;}throw std::runtime_error("unsupported accepted");}
}
int main(){try{
    const auto c=cpv::parse_av1_config(config());check(c.depth==8&&c.profile==0&&c.subsampling_x&&c.subsampling_y&&!c.delay_present&&c.obus.empty());
    const auto h=cpv::parse_av1_config(B{0x81,0x40,0x68,0x12,0x0a,1,9});
    check(h.profile==2&&h.depth==12&&h.delay_present&&h.delay_minus_one==2&&h.obus.size()==1&&h.obus[0].payload_offset==2);
    for(const B& b:{B{},B{1,0,0,0},B{0x81,0,0x20,0},B{0x81,0,0,1},B{0x81,0,0,0x80},B{0x81,0,0,0,0x0a,0},B{0x81,0,0,0,0x12,0,0x0a,1,9}})
        invalid([&]{(void)cpv::parse_av1_config(b);});
    unsupported([]{(void)cpv::parse_av1_config(B{0x81,0x60,0,0});});
    for(bool mdat:{false,true}){
        Options o;o.mdat=mdat;auto b=fixture(o);const auto p=cpv::parse_avif_primary(b);
        check(p.id==7&&p.width==33&&p.height==17&&p.extents.size()==7&&p.data==sample()&&p.obus.size()==2);
        check(p.pixel_depths==B({8,8,8})&&p.colors.size()==1&&p.colors.front().full_range&&p.transforms.size()==1);
    }
    Options o;o.unknown_essential=true;unsupported([&]{(void)cpv::parse_avif_primary(fixture(o));});
    o={};o.sequence=true;unsupported([&]{(void)cpv::parse_avif_primary(fixture(o));});
    o={};o.wrong_type=true;unsupported([&]{(void)cpv::parse_avif_primary(fixture(o));});
    o={};o.duplicate=true;invalid([&]{(void)cpv::parse_avif_primary(fixture(o));});
    o={};o.missing_config=true;invalid([&]{(void)cpv::parse_avif_primary(fixture(o));});
    o={};o.pixi.back()=10;invalid([&]{(void)cpv::parse_avif_primary(fixture(o));});
    o={};o.overrun=true;invalid([&]{(void)cpv::parse_avif_primary(fixture(o));});
    o={};o.data={0x32,1,0};invalid([&]{(void)cpv::parse_avif_primary(fixture(o));});
    o={};o.data={0x0a,1,0,0x0a,1,0,0x32,1,0};invalid([&]{(void)cpv::parse_avif_primary(fixture(o));});
    o={};o.data={0x0a,1,0,0x32,5,0};invalid([&]{(void)cpv::parse_avif_primary(fixture(o));});
    std::cout<<"AVIF direct primary: av1C fields, mdat/idat reordered extents, OBU framing, properties, invalid/unsupported separation PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
