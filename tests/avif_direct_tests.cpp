#include "avif_direct.hpp"
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>

namespace {
using B=std::vector<std::uint8_t>;
unsigned assertions{};
void check(bool value,const char* message){
    ++assertions;if(!value)throw std::runtime_error(message);
}
template<class F>void invalid(F f){
    ++assertions;
    try{f();}
    catch(const cpv::AvifUnsupported&){throw std::runtime_error("expected malformed, got unsupported");}
    catch(const std::runtime_error&){return;}
    throw std::runtime_error("malformed AVIF accepted");
}
template<class F>void unsupported(F f){
    ++assertions;
    try{f();}catch(const cpv::AvifUnsupported&){return;}
    throw std::runtime_error("unsupported AVIF accepted");
}
cpv::HeifColor nclx(unsigned primaries,unsigned transfer,unsigned matrix,bool full){
    cpv::HeifColor c;c.type=cpv::fourcc('n','c','l','x');
    c.primaries=static_cast<std::uint16_t>(primaries);
    c.transfer=static_cast<std::uint16_t>(transfer);
    c.matrix=static_cast<std::uint16_t>(matrix);c.full_range=full;return c;
}
void color_is(const cpv::AvifPrimary& p,const cpv::Av1Sequence& s,
              unsigned primaries,unsigned transfer,unsigned matrix,unsigned range){
    const auto c=cpv::resolve_avif_direct_color(p,s);
    check(c.primaries==primaries&&c.transfer==transfer&&c.matrix==matrix&&c.full_range==range,
          "AVIF effective color disagreement");
}
void color_tests(){
    cpv::AvifPrimary p;
    cpv::Av1Sequence s;s.depth=8;s.sx=s.sy=1;
    s.primaries=1;s.transfer=13;s.matrix=6;
    color_is(p,s,1,13,6,0); // No colr: preserve the AV1 declaration.
    p.colors={nclx(1,13,6,false)};color_is(p,s,1,13,6,0);
    p.colors={nclx(2,2,2,false)};color_is(p,s,1,13,6,0);
    s.transfer=2;p.colors={nclx(2,13,2,false)};color_is(p,s,1,13,6,0);
    s.primaries=s.transfer=s.matrix=2;s.full_range=1;
    p.colors={nclx(9,14,9,true)};color_is(p,s,9,14,9,1);
    p.colors.clear();color_is(p,s,2,2,2,1);

    s.primaries=1;s.transfer=13;s.matrix=6;s.full_range=0;
    for(const auto& c:{nclx(9,13,6,false),nclx(1,1,6,false),nclx(1,13,9,false)}){
        p.colors={c};unsupported([&]{(void)cpv::resolve_avif_direct_color(p,s);});
    }
    p.colors={nclx(2,2,2,true)};
    unsupported([&]{(void)cpv::resolve_avif_direct_color(p,s);});
    s.full_range=1;p.colors={nclx(2,2,2,false)};
    unsupported([&]{(void)cpv::resolve_avif_direct_color(p,s);});

    // The SDR support boundary is independent of whether it was specified in
    // the container or in AV1. These are metadata tests, not pixel oracles.
    p.colors.clear();s.full_range=0;
    for(unsigned transfer:{1u,2u,4u,5u,6u,7u,13u,14u,15u}){
        s.transfer=transfer;color_is(p,s,1,transfer,6,0);
        s.transfer=2;p.colors={nclx(2,transfer,2,false)};color_is(p,s,1,transfer,6,0);
        p.colors.clear();
    }
    for(unsigned transfer:{0u,3u,8u,9u,10u,11u,12u,16u,17u,18u,255u}){
        s.transfer=transfer;unsupported([&]{(void)cpv::resolve_avif_direct_color(p,s);});
        s.transfer=2;p.colors={nclx(2,transfer,2,false)};
        unsupported([&]{(void)cpv::resolve_avif_direct_color(p,s);});p.colors.clear();
    }
    s.transfer=13;s.sx=s.sy=0;
    for(unsigned matrix:{0u,1u,2u,4u,5u,6u,7u,9u}){
        s.matrix=matrix;color_is(p,s,1,13,matrix,0);
        s.matrix=2;p.colors={nclx(2,2,matrix,false)};color_is(p,s,1,13,matrix,0);
        p.colors.clear();
    }
    for(unsigned matrix:{3u,8u,10u,11u,12u,13u,14u,255u}){
        s.matrix=matrix;unsupported([&]{(void)cpv::resolve_avif_direct_color(p,s);});
        s.matrix=2;p.colors={nclx(2,2,matrix,false)};
        unsupported([&]{(void)cpv::resolve_avif_direct_color(p,s);});p.colors.clear();
    }
    s.matrix=0;s.sx=1;
    unsupported([&]{(void)cpv::resolve_avif_direct_color(p,s);});
    s.sy=1;unsupported([&]{(void)cpv::resolve_avif_direct_color(p,s);});
    s.mono=1;color_is(p,s,1,13,0,0); // A monochrome plane needs no chroma upsampling.
    s.mono=0;s.matrix=6;
    for(unsigned field=0;field<3;++field){
        auto a=s;
        if(field==0)a.primaries=256;else if(field==1)a.transfer=256;else a.matrix=256;
        unsupported([&]{(void)cpv::resolve_avif_direct_color(p,a);});
        auto c=nclx(2,2,2,false);
        if(field==0)c.primaries=256;else if(field==1)c.transfer=256;else c.matrix=256;
        p.colors={c};unsupported([&]{(void)cpv::resolve_avif_direct_color(p,s);});p.colors.clear();
    }
    s.full_range=2;invalid([&]{(void)cpv::resolve_avif_direct_color(p,s);});s.full_range=0;
    p.colors={nclx(1,13,6,false),nclx(1,13,6,false)};
    invalid([&]{(void)cpv::resolve_avif_direct_color(p,s);});
    for(const auto type:{cpv::fourcc('p','r','o','f'),cpv::fourcc('r','I','C','C'),cpv::fourcc('z','z','z','z')}){
        cpv::HeifColor c;c.type=type;c.profile={0,128};p.colors={c};
        unsupported([&]{(void)cpv::resolve_avif_direct_color(p,s);});
        p.colors={nclx(1,13,6,false),c};
        unsupported([&]{(void)cpv::resolve_avif_direct_color(p,s);});
        p.colors={c,nclx(1,13,6,false)};
        unsupported([&]{(void)cpv::resolve_avif_direct_color(p,s);});
    }
}

void append(B& a,const B& b){a.insert(a.end(),b.begin(),b.end());}
void be(B& b,unsigned v,unsigned n){for(unsigned i=n;i>0;--i)b.push_back(static_cast<std::uint8_t>(v>>(8*(i-1))));}
B box(std::string_view type,const B& data){
    B b;be(b,static_cast<unsigned>(data.size()+8),4);b.insert(b.end(),type.begin(),type.end());append(b,data);return b;
}
B obu(unsigned type,const B& payload,bool extension=false,unsigned ids=0){
    B b{static_cast<std::uint8_t>((type<<3)|2u|(extension?4u:0u))};
    if(extension)b.push_back(static_cast<std::uint8_t>(ids));
    b.push_back(static_cast<std::uint8_t>(payload.size()));append(b,payload);return b;
}
struct Property {std::string_view type;B data;bool essential=false;};
struct Item {unsigned id;std::string_view type;};
struct Reference {std::string_view type;unsigned from;std::vector<unsigned> to;};
struct Options {
    B config{0x81,0,0x0c,0},data{0x0a,1,0,0x32,1,0};
    std::vector<Property> properties;
    std::vector<Item> items;
    std::vector<Reference> references;
    bool groups=false;
};
B item_info(unsigned id,std::string_view type){
    B b{2,0,0,0};be(b,id,2);be(b,0,2);b.insert(b.end(),type.begin(),type.end());b.push_back(0);
    if(type=="mime"){
        constexpr std::string_view mime="application/rdf+xml";b.insert(b.end(),mime.begin(),mime.end());b.push_back(0);
    }
    return box("infe",b);
}
B fixture(const Options& o={}){
    B f=box("ftyp",{'a','v','i','f',0,0,0,0,'m','i','f','1'});
    B meta{0,0,0,0};append(meta,box("pitm",{0,0,0,0,0,7}));
    B info{0,0,0,0};be(info,static_cast<unsigned>(o.items.size()+1),2);append(info,item_info(7,"av01"));
    for(const auto& item:o.items)append(info,item_info(item.id,item.type));
    append(meta,box("iinf",info));
    B loc{1,0,0,0,0x44,0,0,1,0,7,0,1,0,0,0,1};be(loc,0,4);be(loc,static_cast<unsigned>(o.data.size()),4);
    append(meta,box("iloc",loc));append(meta,box("idat",o.data));
    B props=box("ispe",{0,0,0,0,0,0,0,33,0,0,0,17});append(props,box("av1C",o.config));
    append(props,box("pixi",{0,0,0,0,3,8,8,8}));
    B associations{0x81,0x82,0x83};unsigned index=4;
    for(const auto& p:o.properties){
        append(props,box(p.type,p.data));associations.push_back(static_cast<std::uint8_t>(index++|(p.essential?0x80u:0u)));
    }
    B ipma{0,0,0,0,0,0,0,1,0,7,static_cast<std::uint8_t>(associations.size())};append(ipma,associations);
    B iprp=box("ipco",props);append(iprp,box("ipma",ipma));append(meta,box("iprp",iprp));
    if(!o.references.empty()){
        B refs{0,0,0,0};
        for(const auto& r:o.references){
            B payload;be(payload,r.from,2);be(payload,static_cast<unsigned>(r.to.size()),2);
            for(const auto id:r.to)be(payload,id,2);
            append(refs,box(r.type,payload));
        }
        append(meta,box("iref",refs));
    }
    if(o.groups)append(meta,box("grpl",{}));
    append(f,box("meta",meta));return f;
}
// These fixtures intentionally have a truncated sequence, not fake pixels.
// Reaching this failure proves that a harmless container feature was admitted;
// deferred features must be rejected by the container scope gate before it.
void reaches_sequence(const Options& o){
    ++assertions;
    try{(void)cpv::decode_avif_direct_primary(fixture(o));}
    catch(const cpv::AvifUnsupported&){throw std::runtime_error("harmless direct container feature rejected");}
    catch(const std::runtime_error& e){
        if(std::string_view(e.what())=="AV1 truncated sequence")return;
        throw std::runtime_error(std::string("direct fixture failed before sequence: ")+e.what());
    }
    throw std::runtime_error("truncated AV1 unexpectedly decoded");
}
void rejects_scope(const Options& o){unsupported([&]{(void)cpv::decode_avif_direct_primary(fixture(o));});}
void scope_tests(){
    reaches_sequence({});
    Options o;o.properties={{"zzzz",{7},false}};reaches_sequence(o);
    o.properties.front().essential=true;rejects_scope(o);
    for(const auto type:{"irot","imir"}){
        for(unsigned value=0;value<(std::string_view(type)=="irot"?4u:2u);++value){
            o={};o.properties={{type,{static_cast<std::uint8_t>(value)},false}};rejects_scope(o);
        }
    }
    B aperture;for(unsigned v:{33u,1u,17u,1u,0u,1u,0u,1u})be(aperture,v,4);
    o={};o.properties={{"clap",aperture,false}};rejects_scope(o);
    for(unsigned ratio:{1u,7u}){
        B aspect;be(aspect,ratio,4);be(aspect,ratio,4);
        o={};o.properties={{"pasp",aspect,false}};reaches_sequence(o);
    }
    o={};o.properties={{"pasp",{0,0,0,2,0,0,0,1},false}};rejects_scope(o);
    o={};o.properties={{"pasp",{0,0,0,0,0,0,0,1},false}};
    invalid([&]{(void)cpv::decode_avif_direct_primary(fixture(o));});
    o={};o.properties={{"irot",{4},false}};
    invalid([&]{(void)cpv::decode_avif_direct_primary(fixture(o));});
    // Even nonessential known rendering/dependency properties must not vanish.
    for(const auto type:{"auxC","clli","mdcv","cclv","amve","reve","ndwt"}){
        o={};o.properties={{type,B(32,0),false}};rejects_scope(o);
    }
    o={};o.groups=true;rejects_scope(o);
    for(const auto type:{"auxl","prem","dimg","thmb","cdsc","zzzz"}){
        for(bool outgoing:{false,true}){
            o={};o.items={{8,"av01"}};
            o.references={{type,outgoing?7u:8u,{outgoing?8u:7u}}};rejects_scope(o);
        }
    }
    for(const auto type:{"Exif","mime"}){
        o={};o.items={{8,type}};o.references={{"cdsc",8,{7}}};reaches_sequence(o);
        o.references={{"cdsc",7,{8}}};rejects_scope(o);
    }
    o={};o.items={{8,"av01"},{9,"av01"}};o.references={{"zzzz",8,{9}}};reaches_sequence(o);

    o={};o.config[3]=0x10;rejects_scope(o);
    for(unsigned type:{0u,2u,3u,4u,5u,6u,7u,8u,14u}){
        o={};append(o.config,obu(type,{0}));rejects_scope(o);
    }
    o={};append(o.config,obu(15,{}));reaches_sequence(o);
    o={};append(o.config,obu(1,{0}));append(o.config,obu(15,{0}));reaches_sequence(o);
    o={};append(o.config,obu(15,{},true,8));rejects_scope(o);
    for(unsigned type:{0u,5u,7u,8u,9u,14u}){
        o={};append(o.data,obu(type,{0}));rejects_scope(o);
    }
    o={};append(o.data,obu(2,{}));append(o.data,obu(15,{0}));reaches_sequence(o);
    o={};append(o.data,obu(2,{0}));
    invalid([&]{(void)cpv::decode_avif_direct_primary(fixture(o));});
    o={};o.data=obu(1,{0},true);append(o.data,obu(3,{0}));append(o.data,obu(4,{0}));reaches_sequence(o);
    o={};o.data=obu(1,{0},true,32);append(o.data,obu(6,{0}));rejects_scope(o);
    o={};o.data=obu(1,{0x60});append(o.data,obu(6,{0}));rejects_scope(o); // AV1 unsupported mapped at API boundary.
    o={};o.data={0x0a,1,0,0x32,5,0};
    invalid([&]{(void)cpv::decode_avif_direct_primary(fixture(o));});
}
}
int main(){try{
    color_tests();scope_tests();
    std::cout<<"AVIF direct color reconciliation, scoped dependencies and classified rejection: "<<assertions<<" checks PASS\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
