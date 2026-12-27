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
    // Direct-header reconciliation tests: use known declarations, including
    // coded versus upscaled width. Container structure remains separately tested.
    cpv::AvifPrimary p;p.width=33;p.height=17;p.config=cpv::parse_av1_config(config());p.pixel_depths={8,8,8};
    cpv::Av1Sequence s;s.depth=8;s.sx=s.sy=1;s.max_width=33;s.max_height=17;
    cpv::Av1FramePrefix f;f.width=29;f.upscaled_width=f.render_width=33;f.height=f.render_height=17;f.use_superres=1;
    cpv::validate_avif_direct_headers(p,s,f);
    auto still=s;still.still_picture=1;still.level=4;
    auto high=p;
    high.config.level=4;high.config.chroma_position=2;
    invalid([&]{cpv::validate_avif_direct_headers(high,still,f);});
    high.config.profile=still.profile=1;
    high.config.subsampling_x=high.config.subsampling_y=false;still.sx=still.sy=0;
    cpv::validate_avif_direct_headers(high,still,f);
    high.config.chroma_position=3;
    invalid([&]{cpv::validate_avif_direct_headers(high,still,f);});
    auto unspecified=s;unspecified.level=31;unspecified.still_picture=1;
    cpv::validate_avif_direct_headers(p,unspecified,f);
    unspecified.still_picture=0;
    invalid([&]{cpv::validate_avif_direct_headers(p,unspecified,f);});
    for(unsigned n=0;n<8;++n){
        auto q=p;
        switch(n){case 0:++q.config.profile;break;case 1:++q.config.level;break;case 2:q.config.tier=true;break;
            case 3:q.config.depth=10;break;case 4:q.config.monochrome=true;break;case 5:q.config.subsampling_x=false;break;
            case 6:q.config.subsampling_y=false;break;case 7:q.config.chroma_position=1;break;}
        invalid([&]{cpv::validate_avif_direct_headers(q,s,f);});
    }
    auto q=p;q.width=f.width;invalid([&]{cpv::validate_avif_direct_headers(q,s,f);});
    q=p;++q.height;invalid([&]{cpv::validate_avif_direct_headers(q,s,f);});
    q=p;q.pixel_depths[0]=12;invalid([&]{cpv::validate_avif_direct_headers(q,s,f);});
    q=p;q.pixel_depths.pop_back();invalid([&]{cpv::validate_avif_direct_headers(q,s,f);});
    auto ff=f;ff.width=34;invalid([&]{cpv::validate_avif_direct_headers(p,s,ff);});
    ff=f;ff.render_width=32;unsupported([&]{cpv::validate_avif_direct_headers(p,s,ff);});
    auto ss=s;ss.max_width=32;invalid([&]{cpv::validate_avif_direct_headers(p,ss,f);});
    ss=s;ss.chroma_position=3;q=p;q.config.chroma_position=3;invalid([&]{cpv::validate_avif_direct_headers(q,ss,f);});
    check(h.sequence_payload==B({9}));
    p.data={0x32,1,0};invalid([&]{(void)cpv::inspect_avif_direct_headers(p);});
    p.data={0x0a,1,0,0x32,1,0};p.config.sequence_payload={1};
    unsupported([&]{(void)cpv::inspect_avif_direct_headers(p);});
    std::cout<<"AVIF direct header reconciliation: format, post-superres geometry, render scope, config sequence and negatives PASS\n";
    std::cout<<"AVIF direct primary: av1C fields, mdat/idat reordered extents, OBU framing, properties, invalid/unsupported separation PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
