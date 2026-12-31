#include "avif_raster.hpp"
#include <algorithm>
#include <bit>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>

namespace {
using B=std::vector<std::uint8_t>;
unsigned checks{};
void check(bool good,const char* message){++checks;if(!good)throw std::runtime_error(message);}
template<class F>void rejects(const char* name,bool scope,F f){
    ++checks;
    try{f();}
    catch(const cpv::AvifUnsupported& e){
        if(scope)return;
        throw std::runtime_error(std::string(name)+": expected malformed, got "+e.what());
    }catch(const std::runtime_error& e){
        if(!scope)return;
        throw std::runtime_error(std::string(name)+": expected unsupported, got "+e.what());
    }
    throw std::runtime_error(std::string(name)+": unexpectedly accepted");
}
void append(B& a,const B& b){a.insert(a.end(),b.begin(),b.end());}
void be(B& b,unsigned value,unsigned width){
    for(unsigned i=width;i;--i)b.push_back(static_cast<std::uint8_t>(value>>(8*(i-1))));
}
B box(std::string_view type,const B& data){
    B out;be(out,static_cast<unsigned>(data.size()+8),4);out.insert(out.end(),type.begin(),type.end());append(out,data);return out;
}
B obu(unsigned type,const B& payload){
    B out{static_cast<std::uint8_t>((type<<3)|2u)};be(out,static_cast<unsigned>(payload.size()),1);append(out,payload);return out;
}
struct Writer {
    B data;unsigned bit{};
    void put(unsigned value,unsigned count){
        for(unsigned n=count;n;--n){
            if(!(bit%8))data.push_back(0);
            data.back()|=static_cast<std::uint8_t>(((value>>(n-1))&1u)<<(7-bit%8));++bit;
        }
    }
    void end(){put(1,1);while(bit%8)put(0,1);}
};
struct Property {std::string_view type;B payload;bool essential=false;};
struct Item {
    explicit Item(unsigned identifier=0):id(identifier){}
    unsigned id{};std::string_view type="av01";
    unsigned width=96,height=64,depth=8,format=1,range=0,primaries=2,transfer=2,matrix=2,location=0;
    bool hidden=false,config=true;
    unsigned rows=2,columns=2;
    std::vector<unsigned> tiles;
    std::vector<Property> properties;
    std::optional<B> payload;
};
struct Reference {std::string_view type;unsigned from{};std::vector<unsigned> to;};
struct File {
    unsigned primary=1;bool groups=false,sequence=false,moov=false;
    std::vector<Item> items{Item{1}};
    std::vector<Reference> references;
};
cpv::Av1Sequence format(const Item& item){
    cpv::Av1Sequence s;s.depth=item.depth;s.mono=item.format==0;
    s.sx=item.format!=3;s.sy=item.format<=1;
    s.profile=item.depth==12?2u:item.format==3?1u:item.format==2?2u:0u;
    s.primaries=item.primaries;s.transfer=item.transfer;s.matrix=item.matrix;s.full_range=item.range;
    s.chroma_position=s.mono?0:item.location;return s;
}
B config(const Item& item){
    const auto s=format(item);
    return {0x81,static_cast<std::uint8_t>(s.profile<<5),static_cast<std::uint8_t>(
        (item.depth>8?0x40u:0u)|(item.depth==12?0x20u:0u)|(s.mono?0x10u:0u)|
        (s.sx<<3)|(s.sy<<2)|s.chroma_position),0};
}
B coded_payload(const Item& item){
    const auto s=format(item);Writer w;
    w.put(s.profile,3);w.put(1,1);w.put(1,1);w.put(0,5);
    const unsigned wb=std::max(1u,static_cast<unsigned>(std::bit_width(item.width-1)));
    const unsigned hb=std::max(1u,static_cast<unsigned>(std::bit_width(item.height-1)));
    w.put(wb-1,4);w.put(hb-1,4);w.put(item.width-1,wb);w.put(item.height-1,hb);
    w.put(0,6); // 64 SB, no filter-intra/edge/superres/CDEF/restoration.
    w.put(item.depth>8,1);if(s.profile==2&&item.depth>8)w.put(item.depth==12,1);
    if(s.profile!=1)w.put(s.mono,1);
    w.put(1,1);w.put(item.primaries,8);w.put(item.transfer,8);w.put(item.matrix,8);
    const bool identity=!s.mono&&item.primaries==1&&item.transfer==13&&item.matrix==0;
    if(!identity){
        w.put(item.range,1);
        if(!s.mono&&s.profile==2&&item.depth==12){w.put(s.sx,1);if(s.sx)w.put(s.sy,1);}
        if(!s.mono&&s.sx&&s.sy)w.put(s.chroma_position,2);
    }
    if(!s.mono)w.put(0,1);
    w.put(0,1);w.end();
    B out=obu(1,w.data);
    // Valid displayed-keyframe prefix, intentionally no entropy-coded body.
    // inspect_avif_image must succeed without attempting entropy decoding.
    append(out,obu(6,{0x80}));return out;
}
B grid_payload(const Item& item){
    const unsigned width=item.width>65535||item.height>65535?4u:2u;
    B out{0,static_cast<std::uint8_t>(width==4),static_cast<std::uint8_t>(item.rows-1),static_cast<std::uint8_t>(item.columns-1)};
    be(out,item.width,width);be(out,item.height,width);return out;
}
B auxiliary(std::string_view type="urn:mpeg:mpegB:cicp:systems:auxiliary:alpha"){
    B out{0,0,0,0};out.insert(out.end(),type.begin(),type.end());out.push_back(0);return out;
}
B nclx(unsigned primaries,unsigned transfer,unsigned matrix,bool full){
    B out{'n','c','l','x'};be(out,primaries,2);be(out,transfer,2);be(out,matrix,2);out.push_back(full?128:0);return out;
}
B clap(unsigned width,unsigned height,int horizontal,unsigned hd,int vertical,unsigned vd){
    B out;for(unsigned value:{width,1u,height,1u,static_cast<unsigned>(horizontal),hd,static_cast<unsigned>(vertical),vd})be(out,value,4);
    return out;
}
B fixture(const File& input){
    auto items=input.items;std::sort(items.begin(),items.end(),[](const auto& a,const auto& b){return a.id<b.id;});
    B f=box("ftyp",{'a','v','i',static_cast<std::uint8_t>(input.sequence?'s':'f'),0,0,0,0,'m','i','f','1'});
    B meta{0,0,0,0},primary{0,0,0,0};be(primary,input.primary,2);append(meta,box("pitm",primary));
    B info{0,0,0,0};be(info,static_cast<unsigned>(items.size()),2);
    B loc{1,0,0,0,0x44,0};be(loc,static_cast<unsigned>(items.size()),2);
    B data,props,associations;unsigned property_count=0,association_count=0;
    std::vector<Reference> references=input.references;
    for(const auto& item:items){
        B identity{2,0,0,static_cast<std::uint8_t>(item.hidden)};be(identity,item.id,2);be(identity,0,2);
        identity.insert(identity.end(),item.type.begin(),item.type.end());identity.push_back(0);
        if(item.type=="mime"){
            constexpr std::string_view mime="application/rdf+xml";identity.insert(identity.end(),mime.begin(),mime.end());identity.push_back(0);
        }
        append(info,box("infe",identity));
        const B payload=item.payload?*item.payload:item.type=="grid"?grid_payload(item):item.type=="av01"?coded_payload(item):B{0};
        be(loc,item.id,2);be(loc,1,2);be(loc,0,2);be(loc,1,2);
        be(loc,static_cast<unsigned>(data.size()),4);be(loc,static_cast<unsigned>(payload.size()),4);append(data,payload);
        std::vector<Property> chosen;
        if(item.type=="grid"||item.type=="av01"){
            B size{0,0,0,0};be(size,item.width,4);be(size,item.height,4);chosen.push_back({"ispe",size,true});
            if(item.type=="av01"&&item.config)chosen.push_back({"av1C",config(item),true});
            B pixels{0,0,0,0,static_cast<std::uint8_t>(item.format==0?1:3)};
            for(unsigned n=0;n<(item.format==0?1u:3u);++n)pixels.push_back(static_cast<std::uint8_t>(item.depth));
            chosen.push_back({"pixi",pixels,false});
        }
        chosen.insert(chosen.end(),item.properties.begin(),item.properties.end());
        if(!chosen.empty()){
            ++association_count;be(associations,item.id,2);be(associations,static_cast<unsigned>(chosen.size()),1);
            for(const auto& property:chosen){
                ++property_count;if(property_count>127)throw std::runtime_error("test property fixture budget");
                append(props,box(property.type,property.payload));
                associations.push_back(static_cast<std::uint8_t>(property_count|(property.essential?128u:0u)));
            }
        }
        if(item.type=="grid"&&!item.tiles.empty())references.push_back({"dimg",item.id,item.tiles});
    }
    append(meta,box("iinf",info));append(meta,box("iloc",loc));append(meta,box("idat",data));
    B ipma{0,0,0,0};be(ipma,association_count,4);append(ipma,associations);
    B iprp=box("ipco",props);append(iprp,box("ipma",ipma));append(meta,box("iprp",iprp));
    if(!references.empty()){
        B refs{0,0,0,0};
        for(const auto& ref:references){
            B value;be(value,ref.from,2);be(value,static_cast<unsigned>(ref.to.size()),2);
            for(const auto id:ref.to)be(value,id,2);
            append(refs,box(ref.type,value));
        }
        append(meta,box("iref",refs));
    }
    if(input.groups)append(meta,box("grpl",{}));
    append(f,box("meta",meta));if(input.moov)append(f,box("moov",{}));return f;
}
cpv::AvifImageInfo inspect(const File& f){return cpv::inspect_avif_image(fixture(f));}
void reject(const char* name,const File& f,bool scope){rejects(name,scope,[&]{(void)inspect(f);});}
File grid_file(unsigned depth=8,unsigned fmt=1){
    File f;Item master{1};master.type="grid";master.width=188;master.height=122;master.depth=depth;master.format=fmt;
    master.tiles={2,2,2,2};Item tile{2};tile.hidden=true;tile.depth=depth;tile.format=fmt;f.items={master,tile};return f;
}
File alpha_file(unsigned depth=8){
    File f;f.items[0].depth=depth;Item alpha{2};alpha.depth=depth;alpha.format=0;alpha.range=1;alpha.hidden=true;
    alpha.properties={{"auxC",auxiliary(),true}};f.items.push_back(alpha);f.references={{"auxl",2,{1}}};return f;
}
void graph_tests(){
    for(unsigned depth:{8u,10u,12u})for(unsigned fmt=0;fmt<4;++fmt){
        File f;f.items[0].depth=depth;f.items[0].format=fmt;auto info=inspect(f);
        check(info.primary_id==1&&info.width==96&&info.height==64&&info.output_width==96&&info.output_height==64&&
              info.depth==depth&&info.mono==(fmt==0)&&!info.alpha&&!info.grid_rows&&info.color_tiles==1,"direct header-only inspection");
        f=grid_file(depth,fmt);info=inspect(f);
        check(info.width==188&&info.height==122&&info.grid_rows==2&&info.grid_columns==2&&info.color_tiles==4&&
              info.depth==depth&&info.mono==(fmt==0),"grid header-only inspection");
    }
    File f;f.items[0].properties={{"clap",clap(91,59,-5,2,-5,2),true},{"irot",{1},true},{"imir",{0},true}};
    auto info=inspect(f);check(info.output_width==59&&info.output_height==91&&info.transforms.size()==3,"primary transform preflight");
    f={};f.items[0].properties={{"pasp",{0,0,0,7,0,0,0,7},false},{"zzzz",{1},false}};
    check(inspect(f).output_width==96,"square pasp and unknown nonessential property");
    Item metadata{3};metadata.type="Exif";f.items.push_back(metadata);f.references={{"cdsc",3,{1}}};
    check(inspect(f).color_tiles==1,"incoming Exif descriptor");
    Item thumbnail{4};f.items.push_back(thumbnail);f.references.push_back({"thmb",4,{1}});
    check(inspect(f).color_tiles==1,"incoming thumbnail does not replace primary");
    for(unsigned depth:{8u,10u,12u}){
        f=alpha_file(depth);f.items[1].transfer=16;
        f.items[1].properties.push_back({"colr",nclx(9,18,9,false),true});
        info=inspect(f);check(info.alpha&&info.alpha_id==2&&info.alpha_tiles==1&&info.depth==depth&&info.color.transfer==2,
                            "alpha CICP and colr do not affect display color");
        f.items[1].properties.back()={"colr",{'p','r','o','f',1},true};
        check(inspect(f).alpha,"alpha ICC is ignored");
        f.items[1].properties.back()={"colr",{'z','z','z','z',1},true};
        check(inspect(f).alpha,"alpha unknown color type is ignored");
        f=grid_file(depth);Item ag{3};ag.type="grid";ag.width=188;ag.height=122;ag.depth=depth;ag.format=0;
        ag.rows=2;ag.columns=3;ag.tiles={4,4,4,4,4,4};ag.properties={{"auxC",auxiliary(),true}};
        Item at{4};at.width=64;at.height=64;at.depth=depth;at.format=0;at.range=1;at.hidden=true;
        f.items.push_back(ag);f.items.push_back(at);f.references={{"auxl",3,{1}}};info=inspect(f);
        check(info.alpha&&info.color_tiles==4&&info.alpha_tiles==6,"independent color/alpha grid layouts");
        f.items[2].type="av01";f.items[2].range=1;f.items[2].tiles.clear();info=inspect(f);
        check(info.alpha_tiles==1&&info.color_tiles==4,"grid color with direct alpha");
    }

    f={};f.items[0].hidden=true;reject("hidden primary",f,false);
    f=grid_file();f.items[0].hidden=true;reject("hidden grid primary",f,false);
    f={};f.items[0].config=false;reject("missing config",f,false);
    f={};f.items[0].type="iovl";reject("unsupported derived primary",f,true);
    f={};f.groups=true;reject("presentation group",f,true);
    f={};f.sequence=true;reject("sequence brand",f,true);
    f={};f.moov=true;reject("sequence boxes",f,true);
    f={};f.items[0].properties={{"zzzz",{1},true}};reject("essential unknown",f,true);
    f={};f.items[0].properties={{"clli",{0,1,0,1},false}};reject("nonessential HDR presentation",f,true);
    f={};f.items[0].properties={{"auxC",auxiliary(),false}};reject("auxiliary primary",f,true);
    f={};auto coded=coded_payload(f.items[0]);append(coded,obu(5,{0}));f.items[0].payload=coded;reject("metadata OBU",f,true);

    f=grid_file();f.items[0].tiles.clear();reject("missing dimg",f,false);
    f=grid_file();f.items[0].tiles.pop_back();reject("wrong dimg count",f,false);
    f=grid_file();f.references={{"dimg",1,{2,2,2,2}}};reject("duplicate dimg",f,false);
    f=grid_file();f.items[0].tiles[0]=1;reject("grid self cycle",f,false);
    f=grid_file();f.items[0].tiles[0]=99;reject("unknown tile",f,false);
    f=grid_file();f.references={{"dimg",2,{1}}};reject("coded derived cycle",f,false);
    f=grid_file();f.items[1].type="grid";f.items[1].tiles={1,1,1,1};reject("nested cycle",f,true);
    f=grid_file();auto wrong=f.items[0];wrong.width=186;f.items[0].payload=grid_payload(wrong);reject("grid ispe mismatch",f,false);
    f=grid_file();Item other=f.items[1];other.id=3;other.width=128;f.items.push_back(other);f.items[0].tiles={2,3,2,3};
    reject("unequal tile geometry",f,false);
    f.items[2].width=96;f.items[2].format=3;reject("mixed tile layout",f,true);
    f.items[2].format=1;f.items[2].depth=10;reject("mixed tile depth",f,true);
    f.items[2].depth=8;f.items[2].location=1;reject("mixed tile chroma location",f,true);
    f.items[2].location=0;f.items[2].properties={{"colr",nclx(2,2,1,false),false}};reject("mixed tile color",f,true);
    f=grid_file();f.items[1].matrix=1;f.items[0].properties={{"colr",nclx(2,2,9,false),false}};
    reject("grid/tile color conflict",f,true);
    f=grid_file();f.items[1].properties={{"irot",{0},false}};reject("tile-local transform",f,true);
    f=grid_file();f.items[0].width=189;reject("grid output chroma alignment",f,true);
    f=grid_file();f.items[1].width=32;f.items[0].width=62;reject("small grid tile",f,true);
    f=grid_file();f.items[0].properties={{"pixi",{0,0,0,0,3,10,10,10},false}};reject("duplicate derived pixi",f,false);
    f={};Item dependency{2};f.items.push_back(dependency);f.references={{"dimg",1,{2}}};reject("direct dimg",f,false);
    f.references={{"zzzz",2,{1}}};reject("unknown incoming dependency",f,true);
    f.references={{"prem",1,{2}}};reject("prem without alpha",f,true);

    f=alpha_file();f.items[1].properties.clear();reject("alpha without auxC",f,false);
    f=alpha_file();f.items[1].properties[0].payload=auxiliary("urn:mpeg:mpegB:cicp:systems:auxiliary:depth");
    reject("non-alpha auxiliary",f,true);
    f=alpha_file();f.items[1].properties[0].payload.push_back(1);reject("alpha subtype",f,true);
    f=alpha_file();f.items[1].properties.push_back(f.items[1].properties[0]);reject("duplicate auxC",f,false);
    f=alpha_file();f.references.push_back(f.references[0]);reject("duplicate alpha edge",f,false);
    f=alpha_file();other=f.items[1];other.id=3;f.items.push_back(other);f.references.push_back({"auxl",3,{1}});
    reject("multiple alpha layers",f,false);
    f.references.back().to={2};reject("alpha chain",f,false);
    f=alpha_file();f.items[1].range=0;reject("limited alpha",f,false);
    f=alpha_file();f.items[1].format=1;reject("color alpha",f,false);
    f=alpha_file();f.items[1].depth=10;reject("alpha bit depth disagreement",f,false);
    f=alpha_file();f.items[1].width=95;reject("alpha geometry disagreement",f,false);
    f=alpha_file();f.items[1].properties.push_back({"irot",{0},false});reject("alpha-local transform",f,true);
    f=alpha_file();f.references.push_back({"prem",1,{2}});reject("strict premultiplied alpha",f,true);
    check(cpv::inspect_avif_for_display(fixture(f)).alpha,"display associated alpha");
    f.references.push_back({"prem",1,{2}});
    rejects("duplicate associated alpha",true,[&]{(void)cpv::inspect_avif_for_display(fixture(f));});
    f=alpha_file();f.references.push_back({"prem",2,{1}});reject("reverse prem",f,true);
    f=alpha_file();f.references={{"auxl",1,{2}}};reject("outgoing primary auxl",f,false);
    f=alpha_file();f.references={{"auxl",2,{1,1}}};reject("shared alpha targets",f,true);

    f={};f.items[0].properties={{"imir",{0},true},{"irot",{1},true}};reject("noncanonical transform order",f,true);
    f={};f.items[0].properties={{"clap",clap(94,64,0,1,0,1),true}};reject("non-top-left clap",f,true);
    f={};f.items[0].properties={{"clap",clap(97,64,0,1,0,1),true}};reject("outside clap",f,false);
    f={};f.items[0].properties={{"clap",clap(94,64,-1,0,0,1),true}};reject("zero clap denominator",f,false);
}

cpv::Av1NativeRaster raster(unsigned width,unsigned height,unsigned depth,unsigned fmt,unsigned seed){
    Item item{1};item.width=width;item.height=height;item.depth=depth;item.format=fmt;
    cpv::Av1NativeRaster out;out.sequence=format(item);out.plane_count=fmt==0?1:3;
    for(unsigned plane=0;plane<out.plane_count;++plane){
        const auto sx=plane?out.sequence.sx:0,sy=plane?out.sequence.sy:0;auto& p=out.planes[plane];
        p.width=(width+sx)>>sx;p.height=(height+sy)>>sy;p.samples.resize(std::size_t(p.width)*p.height);
        for(unsigned y=0;y<p.height;++y)for(unsigned x=0;x<p.width;++x)
            p.samples[std::size_t(y)*p.width+x]=static_cast<std::uint16_t>((seed*31+plane*17+y*5+x*3)&((1u<<depth)-1));
    }
    return out;
}
void composition_tests(){
    for(unsigned depth:{8u,10u,12u})for(unsigned fmt=0;fmt<4;++fmt){
        std::vector<cpv::Av1NativeRaster> tiles;
        for(unsigned k=0;k<6;++k)tiles.push_back(raster(4,4,depth,fmt,k));
        constexpr unsigned order[]{5,1,3,0,5,2};
        cpv::AvifGridAssembler assembler({2,3,11,7},4,4,tiles.front().sequence);
        for(const auto k:order)assembler.add(tiles[k]);
        auto out=assembler.finish();bool exact=true;
        for(unsigned plane=0;plane<out.plane_count;++plane){
            const auto& dst=out.planes[plane];const auto tw=tiles[0].planes[plane].width,th=tiles[0].planes[plane].height;
            for(unsigned y=0;y<dst.height;++y)for(unsigned x=0;x<dst.width;++x){
                const auto index=order[(y/th)*3+x/tw];const auto& src=tiles[index].planes[plane];
                exact=exact&&dst.samples[std::size_t(y)*dst.width+x]==src.samples[std::size_t(y%th)*tw+x%tw];
            }
        }
        check(exact&&out.planes[0].width==11&&out.planes[0].height==7,"ordered repeated native grid sample composition");
        rejects("grid finish twice",false,[&]{(void)assembler.finish();});
        rejects("grid add after finish",false,[&]{assembler.add(tiles[0]);});
    }
    auto tile=raster(4,4,8,1,0);
    rejects("grid uncovered output",false,[&]{cpv::AvifGridAssembler a({1,2,9,4},4,4,tile.sequence);});
    rejects("grid fully cropped last column",false,[&]{cpv::AvifGridAssembler a({1,2,4,4},4,4,tile.sequence);});
    rejects("grid tile count budget",true,[&]{cpv::AvifGridAssembler a({256,256,1024,1024},4,4,tile.sequence);});
    auto full=raster(4,4,12,3,1);
    rejects("grid plane work budget",true,[&]{cpv::AvifGridAssembler a({64,64,8192,8192},128,128,full.sequence);});
    rejects("unaligned interior chroma",true,[&]{cpv::AvifGridAssembler a({1,2,5,4},3,4,tile.sequence);});
    cpv::AvifGridAssembler incomplete({1,2,7,4},4,4,tile.sequence);incomplete.add(tile);
    rejects("incomplete grid",false,[&]{(void)incomplete.finish();});
    auto malformed=tile;malformed.planes[2].samples.pop_back();
    rejects("truncated native plane",false,[&]{incomplete.add(malformed);});
    malformed=tile;malformed.planes[0].samples.back()=256;
    rejects("out-of-range native sample",false,[&]{incomplete.add(malformed);});
    malformed=tile;malformed.grain_pending=true;
    rejects("pending grain",false,[&]{incomplete.add(malformed);});
    malformed=tile;malformed.sequence.matrix=1;
    rejects("inconsistent display color",true,[&]{incomplete.add(malformed);});
    incomplete.add(tile);check(incomplete.finish().planes[0].width==7,"rejected tile leaves assembly position intact");
}
void alpha_tests(){
    for(unsigned depth:{8u,10u,12u}){
        const unsigned maximum=(1u<<depth)-1;
        std::vector<std::uint16_t> samples{0,1,static_cast<std::uint16_t>(maximum/2),static_cast<std::uint16_t>((maximum+1)/2),
                                          static_cast<std::uint16_t>(maximum-1),static_cast<std::uint16_t>(maximum)};
        cpv::Image image{6,1,B(24)};
        for(unsigned n=0;n<6;++n){image.pixels[n*4]=17;image.pixels[n*4+1]=99;image.pixels[n*4+2]=201;image.pixels[n*4+3]=255;}
        const auto before=image.pixels;
        auto invalid=samples;invalid.back()=static_cast<std::uint16_t>(maximum+1);
        rejects("invalid alpha range",false,[&]{cpv::apply_avif_alpha(image,invalid,6,1,depth);});
        check(image.pixels==before,"alpha rejection must not partially modify pixels");
        cpv::apply_avif_alpha(image,samples,6,1,depth);
        const unsigned expected[]{0,depth==8?1u:0u,127,128,depth==8?254u:255u,255};bool exact=true;
        for(unsigned n=0;n<6;++n)exact=exact&&image.pixels[n*4]==17&&image.pixels[n*4+1]==99&&
            image.pixels[n*4+2]==201&&image.pixels[n*4+3]==expected[n];
        check(exact,"raw full-range alpha rounding and preserved straight RGB");
        std::vector<std::uint16_t> plane(maximum+1);
        cpv::Image strip{maximum+1,1,B(4*(maximum+1))};
        for(unsigned a=0;a<=maximum;++a){
            plane[a]=static_cast<std::uint16_t>(a);
            for(unsigned k=0;k<3;++k)strip.pixels[a*4+k]=std::uint8_t(a*17+k*53);
        }
        const auto input=strip.pixels;
        cpv::apply_avif_alpha(strip,plane,strip.width,1,depth,true);
        for(unsigned a=0;a<=maximum;++a){
            check(strip.pixels[4*a+3]==(a*255+maximum/2)/maximum,"AVIF associated display alpha");
            for(unsigned k=0;k<3;++k){
                const auto value=a?std::min(255u,(input[4*a+k]*maximum+a/2)/a):0;
                check(strip.pixels[4*a+k]==value,"AVIF full precision unassociation");
            }
        }
    }
    cpv::Image image{2,1,{17,99,201,255,19,100,200,255}};
    const std::uint16_t nominal_limited[]{16,235};cpv::apply_avif_alpha(image,nominal_limited,2,1,8);
    check(image.pixels[3]==16&&image.pixels[7]==235,"alpha must not apply limited luma normalization");
    rejects("alpha wrong geometry",false,[&]{cpv::apply_avif_alpha(image,nominal_limited,1,2,8);});
    rejects("alpha wrong bit depth",false,[&]{cpv::apply_avif_alpha(image,nominal_limited,2,1,9);});
}
} // namespace
int main(){try{
    graph_tests();composition_tests();alpha_tests();
    std::cout<<"AVIF image graph, independent grid layouts, native plane composition and straight alpha: "<<checks<<" checks PASS\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
