#include "benchmark_encode.hpp"
namespace cpv::bench::encode {
void encode_hevc(const Source&,bool,Bytes&,Bytes&);
void encode_av1(const Source&,bool,Bytes&,Bytes&);
namespace {
void box(Bytes& b,const char* name,View data){
    be(b,8+unsigned(data.size()));tag(b,name);append(b,data);
}
}
Bytes heif(const Source& s,bool av1,bool ten){
    Bytes config,data;
    if(av1)encode_av1(s,ten,config,data);else encode_hevc(s,ten,config,data);
    Bytes out,meta(4),ft,handler(8),props,iprp;
    auto brand=av1?"avif":"heic";
    tag(ft,brand);be(ft,0);tag(ft,"mif1");tag(ft,brand);if(av1)tag(ft,"miaf");
    box(out,"ftyp",ft);
    tag(handler,"pict");handler.resize(25);box(meta,"hdlr",handler);
    box(meta,"pitm",Bytes{0,0,0,0,0,1});
    Bytes loc{0,0,0,0,68,0,0,1,0,1,0,0,0,1};
    auto offset=out.size()+8+meta.size()+8+loc.size();
    be(loc,0);be(loc,unsigned(data.size()));box(meta,"iloc",loc);
    Bytes inf{0,0,0,0,0,1},item{2,0,0,0,0,1,0,0};
    tag(item,av1?"av01":"hvc1");item.push_back(0);
    box(inf,"infe",item);box(meta,"iinf",inf);
    box(props,av1?"av1C":"hvcC",config);
    Bytes dims(4);be(dims,s.w);be(dims,s.h);box(props,"ispe",dims);
    auto depth=std::uint8_t(ten?10:8);
    box(props,"pixi",Bytes{0,0,0,0,3,depth,depth,depth});
    box(iprp,"ipco",props);
    box(iprp,"ipma",Bytes{0,0,0,0,0,0,0,1,0,1,3,129,130,3});
    box(meta,"iprp",iprp);box(out,"meta",meta);
    for(unsigned i=0;i<4;++i)out[offset+i]=std::uint8_t((out.size()+8)>>(24-8*i));
    box(out,"mdat",data);return out;
}
}
