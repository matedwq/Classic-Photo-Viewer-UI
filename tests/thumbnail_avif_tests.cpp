#include "thumbnail_avif.hpp"
#include "avif_raster.hpp"
#include "avif_playback.hpp"
#include "av1_color.hpp"
#include "av1_inter.hpp"
#include "extra_formats.hpp"
#include "thumbnail_avif_fixtures.hpp"
#include <algorithm>
#include <iostream>
#include <stdexcept>
#include <string_view>

namespace {
using B=std::vector<std::uint8_t>;
unsigned checks{};
void check(bool ok,const char* why){++checks;if(!ok)throw std::runtime_error(why);}
template<class F>void rejects(F&& f,const char* why){bool rejected=false;try{f();}catch(const std::runtime_error&){rejected=true;}check(rejected,why);}
template<class F>void failure(cpv::ThumbnailFailure wanted,F&& f,const char* why){bool rejected=false;try{f();}catch(const cpv::ThumbnailError& e){rejected=e.reason()==wanted;}check(rejected,why);}
void append(B& a,const B& b){a.insert(a.end(),b.begin(),b.end());}
void be(B& bytes,unsigned value,unsigned n){while(n)bytes.push_back(static_cast<std::uint8_t>(value>>(8*--n)));}
B box(std::string_view type,const B& body){B out;be(out,static_cast<unsigned>(body.size()+8),4);out.insert(out.end(),type.begin(),type.end());append(out,body);return out;}
struct Property {std::string_view type;B body;bool essential{};};
struct Item {
    unsigned id{},width{},height{};B config,data;
    bool hidden{};std::string_view type="av01";
    std::vector<Property> extra;
};
struct Reference {std::string_view type;unsigned from;std::vector<unsigned> to;};
Item item(unsigned id,unsigned source){
    using namespace thumbnail_avif_fixture;
    Item out;out.id=id;out.hidden=id!=1;out.width=32u>>source;out.height=24u>>source;
    if(source==0){out.config={config0.begin(),config0.end()};out.data={payload0.begin(),payload0.end()};}
    else if(source==1){out.config={config1.begin(),config1.end()};out.data={payload1.begin(),payload1.end()};}
    else {out.config={config2.begin(),config2.end()};out.data={payload2.begin(),payload2.end()};}
    return out;
}
B alpha(){const std::string_view type="urn:mpeg:mpegB:cicp:systems:auxiliary:alpha";B out(4);out.insert(out.end(),type.begin(),type.end());out.push_back(0);return out;}
B container(const std::vector<Item>& items,const std::vector<Reference>& references={},unsigned primary_id=1){
    B result=box("ftyp",{'a','v','i','f',0,0,0,0,'m','i','f','1'}),meta(4),primary(4),info(4),locations{1,0,0,0,0x44,0},data,properties,associations;
    be(primary,primary_id,2);append(meta,box("pitm",primary));be(info,static_cast<unsigned>(items.size()),2);be(locations,static_cast<unsigned>(items.size()),2);
    unsigned property_count=0;
    for(const auto& value:items){
        B identity{2,0,0,static_cast<std::uint8_t>(value.hidden)};be(identity,value.id,2);be(identity,0,2);identity.insert(identity.end(),value.type.begin(),value.type.end());identity.push_back(0);append(info,box("infe",identity));
        be(locations,value.id,2);be(locations,1,2);be(locations,0,2);be(locations,1,2);be(locations,static_cast<unsigned>(data.size()),4);be(locations,static_cast<unsigned>(value.data.size()),4);append(data,value.data);
        B spatial(4);be(spatial,value.width,4);be(spatial,value.height,4);
        std::vector<Property> own{{"ispe",spatial,true},{"av1C",value.config,true},{"pixi",{0,0,0,0,1,8},false}};own.insert(own.end(),value.extra.begin(),value.extra.end());
        be(associations,value.id,2);be(associations,static_cast<unsigned>(own.size()),1);
        for(const auto& property:own){++property_count;if(property_count>127)throw std::runtime_error("fixture property count");append(properties,box(property.type,property.body));associations.push_back(static_cast<std::uint8_t>(property_count|(property.essential?128:0)));}
    }
    append(meta,box("iinf",info));append(meta,box("iloc",locations));append(meta,box("idat",data));
    B ipma(4);be(ipma,static_cast<unsigned>(items.size()),4);append(ipma,associations);B iprp=box("ipco",properties);append(iprp,box("ipma",ipma));append(meta,box("iprp",iprp));
    if(!references.empty()){B refs(4);for(const auto& reference:references){B body;be(body,reference.from,2);be(body,static_cast<unsigned>(reference.to.size()),2);for(auto id:reference.to)be(body,id,2);append(refs,box(reference.type,body));}append(meta,box("iref",refs));}
    append(result,box("meta",meta));return result;
}
void pixels(const cpv::Image& image,unsigned width,unsigned height,bool opacity=false){
    check(image.width==width&&image.height==height&&image.pixels.size()==std::size_t(width)*height*4,"selected native raster geometry");
    for(unsigned y=0;y<height;++y)for(unsigned x=0;x<width;++x){const auto expected=40+40*(x>=width/2)+80*(y>=height/2);const auto p=(std::size_t(y)*width+x)*4;
        check(image.pixels[p]==expected&&image.pixels[p+1]==expected&&image.pixels[p+2]==expected&&image.pixels[p+3]==(opacity?expected:255),"independent lossless grayscale/alpha values");}
}
void playback(){
    // Synthetic 32x24 full-range gray planes at 6 Hz, lossless AV1,
    // GOP 10. Only the first temporal unit has a sequence header.
    const B coded{
        18,0,10,9,0,0,0,2,39,238,109,124,213,50,11,16,
        0,128,0,0,65,232,194,86,96,128,18,0,50,12,48,3,
        192,128,0,0,70,128,4,0,140,112,18,0,50,17,48,4,
        1,4,0,0,122,0,16,0,0,2,102,189,29,96,116,18,
        0,50,12,48,6,2,8,128,0,70,128,4,0,141,192,18,
        0,50,12,48,9,196,13,16,0,70,128,4,0,140,112};
    const unsigned offsets[]{0,26,42,63,79,95};
    cpv::Av1Video layered,video,combined;
    auto units=std::span<const std::uint8_t>(coded);
    for(unsigned i=0;i<5;++i){
        auto pic=video.decode(units.subspan(offsets[i],offsets[i+1]-offsets[i]));
        // The final predictive sample is an enhancement layer. The
        // decoder must preserve reference pictures across temporal IDs.
        B sample(coded.begin()+offsets[i],coded.begin()+offsets[i+1]);
        const unsigned at=i?2:13;
        sample[at]|=4;
        sample.insert(sample.begin()+at+1,i==4?32:0);
        auto enhanced=layered.decode(sample);
        if(i==4)sample[at+1]|=8;
        auto mixed=combined.decode(sample,true);
        check(mixed->raster.planes[0].samples==pic->raster.planes[0].samples,"spatial and temporal IDs");
        const auto& gray=pic->raster.planes[0];
        check(enhanced->raster.planes[0].samples==gray.samples,"temporal ID samples");
        check(gray.width==32&&gray.height==24&&gray.samples.size()==768&&
              std::all_of(gray.samples.begin(),gray.samples.end(),[&](auto v){return v==(i<2?35:45);}),
              "AV1 predictive sample pixels");
    }
    rejects([&]{cpv::Av1Video fresh;fresh.decode(units.subspan(26,16));},"orphan AV1 prediction");
    rejects([&]{cpv::Av1Video fresh;fresh.decode(units.first(25));},"short AV1 keyframe");
    // Uniform gray ramp with hidden future references, compound skip and
    // show_existing_frame. Check every displayed sample in presentation order.
    const B ramp{
        18,0,10,9,0,0,0,2,39,238,109,124,213,50,11,16,
        0,128,0,0,65,232,195,50,183,128,18,0,50,17,32,4,
        224,64,0,0,61,0,8,0,0,2,126,186,191,63,192,50,
        12,40,2,224,128,0,0,163,64,7,0,143,192,50,12,48,
        3,194,0,0,129,70,128,14,0,143,192,18,0,26,1,168,
        18,0,50,11,48,6,68,9,128,1,70,128,14,0,140,18,
        0,50,12,48,8,0,17,48,1,70,128,4,0,151,16};
    const unsigned boundaries[]{0,26,75,80,95,111};
    cpv::Av1Video reordered;
    for(unsigned i=0;i<5;++i){
        auto unit=std::span<const std::uint8_t>(ramp).subspan(boundaries[i],boundaries[i+1]-boundaries[i]);
        auto pic=reordered.decode(unit);
        const auto& samples=pic->raster.planes[0].samples;
        check(samples.size()==768&&std::all_of(samples.begin(),samples.end(),[i](auto v){return v==20*(i+1);}),
              "AV1 reordered compound pixels");
    }
    // Synthetic gray pictures verified against independent raw planes.
    // The hidden key can be shown once. The next prediction uses that key.
    const B hidden{18,0,10,9,0,0,0,2,39,238,109,124,213,50,12,8,0,255,32,0,0,65,232,194,86,96,128,26,1,136};
    cpv::Av1Video hiddenKey;
    check(hiddenKey.decode(hidden)->raster.planes[0].samples==std::vector<std::uint16_t>(768,35),
          "hidden key with show-existing");
    rejects([&]{hiddenKey.decode(B{26,1,136});},"hidden key cannot be shown twice");
    check(hiddenKey.decode(units.subspan(26,16))->raster.planes[0].samples.front()==35,
          "references after hidden key");
    const B scalable{18,0,10,12,0,19,1,0,128,129,19,247,54,190,106,128,50,11,16,0,128,0,0,65,232,194,86,96,128,54,8,11,16,0,128,0,0,65,232,195,50,183,128};
    const auto master=item(1,0);
    auto layeredItem=master;
    layeredItem.data=scalable;
    layeredItem.config={129,0,28,0};
    layeredItem.extra={{"a1lx",{0,0,29,0,0,0,0},false},{"lsel",{255,255},true},{"a1op",{0},true}};
    auto solid=[&](unsigned value){
        bool base=true;
        auto im=cpv::decode_avif_for_display(container({layeredItem}),&base);
        check(!base&&im.width==32&&im.height==24,"selected scalable image");
        for(unsigned i=0;i<768;i++)
            check(im.pixels[4*i]==value&&im.pixels[4*i+3]==255,"scalable sample");
    };
    solid(20);
    layeredItem.extra[2].body[0]=1;
    solid(35);
    layeredItem.extra[2].body[0]=2;
    rejects([&]{solid(35);},"invalid operating point");
    layeredItem.extra[2].body[0]=0;
    layeredItem.extra[1].body={0,0};
    solid(35);
    layeredItem.extra[0].body[2]=28;
    rejects([&]{solid(35);},"layer index must end at OBU boundary");
    auto bytes=container({master});bytes[11]='s';
    B data=master.data;append(data,master.data);
    auto offset=unsigned(bytes.size()+8);
    append(bytes,box("mdat",data));
    auto words=[](std::initializer_list<unsigned> list){B b;for(auto n:list)be(b,n,4);return b;};
    auto movie=[&](unsigned pos,bool dependent,bool wide=false,bool edited=false,unsigned rate=65536,bool compact=false,bool single=false){
        auto track=box("stsd",words({0,1,8,0x61763031}));
        if(compact){
            append(track,box("stz2",words({0,16,2,unsigned(master.data.size())*65537u})));
            append(track,box("ctts",words({0,1,2,0})));
        }else append(track,box("stsz",words({0,unsigned(master.data.size()),single?1u:2u})));
        append(track,wide?box("co64",words({0,1,0,pos})):box("stco",words({0,1,pos})));
        append(track,box("stsc",words({0,1,1,single?1u:2u,1})));
        append(track,box("stts",single?words({0,1,1,225}):words({0,2,1,100,1,125})));
        if(dependent)append(track,box("stss",words({0,1,1})));
        auto media=box("mdhd",words({0,0,0,1000,225}));
        append(media,box("hdlr",words({0,0,0x70696374})));
        append(media,box("minf",box("stbl",track)));
        auto trak=box("mdia",media);
        if(wide){
            append(trak,box("tkhd",words({0,0,0,1,0,450})));
            append(trak,box("edts",box("elst",words({1,1,225,0,65536}))));
        }
        B moov;
        if(edited){
            append(moov,box("mvhd",words({0,0,0,2000,300})));
            append(trak,box("edts",box("elst",words({0,2,200,100,rate,100,25,rate}))));
        }
        append(moov,box("trak",trak));
        auto blob=bytes;append(blob,box("moov",moov));
        return blob;
    };
    {
        auto implicit=movie(offset,false);
        auto pos=std::ranges::search(implicit,std::string_view("pitm"));
        check(!pos.empty(),"test primary box");
        *pos.begin()='x';
        cpv::AvifPlayback first(implicit);
        pixels(first.image(),32,24);
        check(first.advance(),"implicit AVIS primary");
        check(cpv::decode_avif_thumbnail(implicit,16).image.width==32,"implicit AVIS thumbnail");
        implicit[11]='f';
        rejects([&]{cpv::decode_avif_for_display(implicit);},"still needs a primary");
    }
    cpv::AvifPlayback packed(movie(offset,false,false,false,65536,true));
    check(packed.delay_ms()==100&&packed.advance()&&packed.delay_ms()==125&&!packed.advance(),"AVIS compact sizes");
    auto fragmented=[&](bool badOffset){
        B track=box("stsd",words({0,1,8,0x61763031}));
        append(track,box("stsz",words({0,0,0})));
        auto media=box("mdhd",words({0,0,0,1000,225}));
        append(media,box("hdlr",words({0,0,0x70696374})));
        append(media,box("minf",box("stbl",track)));
        auto trak=box("tkhd",words({0,0,0,1,0,225}));
        append(trak,box("mdia",media));
        auto moov=box("trak",trak);
        append(moov,box("mvex",box("trex",words({0,1,1,0,unsigned(master.data.size()),0}))));
        auto blob=bytes;append(blob,box("moov",moov));
        auto fragment=[&](unsigned delta){
            auto traf=box("tfhd",words({0x20000,1}));
            append(traf,box("tfdt",words({0,0})));
            append(traf,box("trun",words({0x101,2,delta,100,125})));
            return box("moof",box("traf",traf));
        };
        append(blob,fragment(unsigned(fragment(0).size()+(badOffset?4:8))));
        append(blob,box("mdat",data));
        return blob;
    };
    cpv::AvifPlayback pieces(fragmented(false));
    check(pieces.delay_ms()==100&&pieces.advance()&&pieces.delay_ms()==125&&!pieces.advance(),"AVIS fragmented media");
    rejects([&]{cpv::AvifPlayback bad(fragmented(true));},"fragment points into media header");
    cpv::AvifPlayback edited(movie(offset,false,false,true));
    check(edited.delay_ms()==100&&edited.advance()&&edited.delay_ms()==50&&!edited.advance(),"AVIS ordered edits");
    cpv::AvifPlayback fast(movie(offset,false,false,true,131072));
    check(fast.delay_ms()==63&&fast.advance()&&fast.delay_ms()==38&&fast.advance()&&
          fast.delay_ms()==12&&!fast.advance(),"double rate edits");
    cpv::AvifPlayback slow(movie(offset,false,false,true,32768));
    check(slow.delay_ms()==100&&slow.advance()&&slow.delay_ms()==50&&!slow.advance(),"half rate edits");
    rejects([&]{cpv::AvifPlayback reverse(movie(offset,false,false,true,0xffff0000));},"reverse edits");
    {
        auto mask=item(4,0);
        mask.extra.push_back({"auxC",alpha(),true});
        auto stream=container({master,mask},{{"auxl",4,{1}}});
        stream[11]='s';
        auto start=unsigned(stream.size()+8);
        append(stream,box("mdat",data));
        auto matte=[&](unsigned length){
            auto track=box("stsd",words({0,1,8,0x61763031}));
            append(track,box("stsz",words({0,unsigned(master.data.size()),1})));
            append(track,box("stco",words({0,1,start})));
            append(track,box("stsc",words({0,1,1,1,1})));
            append(track,box("stts",words({0,1,1,length})));
            auto media=box("mdhd",words({0,0,0,1000,length}));
            append(media,box("hdlr",words({0,0,0x61757876})));
            append(media,box("minf",box("stbl",track)));
            auto moov=movie(start,false);
            B tracks(moov.begin()+bytes.size()+8,moov.end());
            append(tracks,box("trak",box("mdia",media)));
            B blob=stream;append(blob,box("moov",tracks));
            return blob;
        };
        // Five predictive alpha samples (including hidden references)
        // span two colour samples. Split the third mask at the colour change.
        auto varying=[&](unsigned tick,bool reorder=false){
            auto track=box("stsd",words({0,1,8,0x61763031}));
            auto sizes=words({0,0,5});
            for(unsigned k=0;k<5;++k)be(sizes,boundaries[k+1]-boundaries[k],4);
            append(track,box("stsz",sizes));
            append(track,box("stco",words({0,1,unsigned(stream.size()+8)})));
            append(track,box("stsc",words({0,1,1,5,1})));
            append(track,box("stts",words({0,1,5,tick})));
            if(reorder)append(track,box("ctts",words({0x01000000,3,1,tick,1,0u-tick,3,0})));
            append(track,box("stss",words({0,1,1})));
            auto media=box("mdhd",words({0,0,0,2000,5*tick}));
            append(media,box("hdlr",words({0,0,0x61757876})));
            append(media,box("minf",box("stbl",track)));
            auto moov=movie(start,false,false,false,65536,false,reorder);
            B tracks(moov.begin()+bytes.size()+8,moov.end());
            append(tracks,box("trak",box("mdia",media)));
            B blob=stream;append(blob,box("mdat",ramp));append(blob,box("moov",tracks));
            return blob;
        };
        cpv::AvifPlayback reordered(varying(90,true));
        for(unsigned value:{40,20,60,80,100}){
            check(reordered.delay_ms()==45&&reordered.image().pixels[3]==value,"reordered matte on still colour");
            check(reordered.advance()==(value!=100),"static colour complete play");
        }
        cpv::AvifPlayback moving(varying(90));
        const unsigned times[]{45,45,10,35,45,45},opacity[]{20,40,60,60,80,100};
        for(unsigned k=0;k<6;++k){
            check(moving.index()==k&&moving.delay_ms()==times[k],"independent mask timing");
            const auto& out=moving.image();
            for(unsigned j=0;j<768;++j)
                check(out.pixels[j*4+3]==opacity[k]&&out.pixels[j*4]==40+40*(j%32>=16)+80*(j>=384),
                      "retimed mask preserves colour and predictive samples");
            check(moving.advance()==(k!=5),"retimed mask complete play");
        }
        rejects([&]{cpv::AvifPlayback bad(varying(88));},"short predictive matte");
        rejects([&]{cpv::AvifPlayback bad(varying(92));},"long predictive matte");
        cpv::AvifPlayback alphaTrack(matte(225));
        pixels(alphaTrack.image(),32,24,true);
        check(alphaTrack.advance(),"static matte next");
        pixels(alphaTrack.image(),32,24,true);
        rejects([&]{cpv::AvifPlayback bad(matte(60));},"short matte");
    }
    auto valid=movie(offset,false);
    cpv::AvifPlayback animation(valid);
    check(animation.index()==0&&animation.delay_ms()==100,"AVIS first sample");
    pixels(animation.image(),32,24);
    check(animation.advance()&&animation.index()==1&&animation.delay_ms()==125,"AVIS timed advance");
    check(!animation.advance()&&animation.completed_plays()==1&&animation.finished(),"AVIS end");
    cpv::AvifPlayback twice(movie(offset,false,true));
    check(twice.advance()&&twice.advance()&&twice.index()==0&&twice.completed_plays()==1,"AVIS co64 loop");
    check(twice.advance()&&!twice.advance()&&twice.finished()&&twice.completed_plays()==2,"AVIS finite repeat");
    rejects([&]{cpv::AvifPlayback p(movie(offset-1,false));},"AVIS sample outside mdat");
    rejects([&]{cpv::AvifPlayback p(movie(offset,true));},"AVIS prediction needs a video sequence header");
    pixels(cpv::decode_avif_for_display(movie(offset,true)),32,24);
    auto raw=cpv::decode_extra(master.data);
    pixels(raw,32,24);
    B ivf(44);ivf[0]='D';ivf[1]='K';ivf[2]='I';ivf[3]='F';ivf[6]=32;
    ivf[8]='A';ivf[9]='V';ivf[10]='0';ivf[11]='1';ivf[12]=32;ivf[14]=24;ivf[24]=1;
    for(unsigned i=0;i<4;i++)ivf[32+i]=std::uint8_t(master.data.size()>>(8*i));
    append(ivf,master.data);pixels(cpv::decode_extra(ivf),32,24);
    ivf.pop_back();rejects([&]{(void)cpv::decode_extra(ivf);},"IVF frame length");
    auto native=cpv::decode_av1_native_raster(master.data);
    for(unsigned edge:{1u,7u,13u,18u,32u}){
        auto thumb=cpv::make_thumbnail(raw,edge);
        auto reduced=cpv::av1_to_bgra(native,true,edge);
        check(thumb.width==reduced.width&&thumb.height==reduced.height&&thumb.pixels==reduced.pixels,
              "AV1 streamed reduction exact area parity");
    }
}
bool cancelled(void*)noexcept{return true;}
}
int main(){try{
    playback();
    auto master=item(1,0),medium=item(2,1),small=item(3,2);
    const std::vector<Reference> refs{{"thmb",2,{1}},{"thmb",3,{1}}};
    const auto bytes=container({master,medium,small},refs),before=bytes;
    const auto primary=cpv::inspect_avif_image(bytes),preview=cpv::inspect_avif_image_item(bytes,2);
    check(primary.primary_id==1&&primary.width==32&&primary.decode_work_pixels==768&&primary.max_decoded_item_pixels==768,"unchanged primary inspection plus exact work counts");
    check(preview.primary_id==1&&preview.width==16&&preview.height==12&&preview.decode_work_pixels==192,"selected inspection keeps real primary identity");
    pixels(cpv::decode_avif_image_primary(bytes),32,24);pixels(cpv::decode_avif_image_item(bytes,2),16,12);
    auto a=cpv::decode_avif_thumbnail(bytes,7);check(a.embedded&&a.selected_id==3&&a.source_width==32&&a.source_height==24&&a.admitted_work_pixels==48,"smallest suitable embedded preview");pixels(a.image,8,6);
    a=cpv::decode_avif_thumbnail(bytes,9);check(a.embedded&&a.selected_id==2&&a.admitted_work_pixels==192,"larger edge selects next sufficient preview");pixels(a.image,16,12);
    a=cpv::decode_avif_thumbnail(bytes,20);check(!a.embedded&&a.selected_id==1&&a.admitted_work_pixels==768,"insufficient preview uses bounded primary");pixels(a.image,32,24);
    check(bytes==before,"selection and native decode preserve original bytes/pitm");
    rejects([&]{cpv::inspect_avif_image_item(bytes,0);},"zero selected ID rejected");
    rejects([&]{cpv::inspect_avif_image_item(bytes,99);},"missing selected item rejected");
    const auto unlinked=container({master,medium});rejects([&]{cpv::inspect_avif_image_item(unlinked,2);},"unlinked direct item cannot be promoted");
    a=cpv::decode_avif_thumbnail(unlinked,8);check(!a.embedded,"unlinked optional image ignored");
    const auto duplicate=container({master,medium},{{"thmb",2,{1}},{"thmb",2,{1}}});
    rejects([&]{cpv::inspect_avif_image_item(duplicate,2);},"duplicate thumbnail relation rejected");
    a=cpv::decode_avif_thumbnail(duplicate,8);check(!a.embedded,"duplicate preview relation safely falls back");
    const auto reversed=container({master,medium},{{"thmb",1,{2}}});rejects([&]{cpv::decode_avif_thumbnail(reversed,8);},"reversed presentation edge is rejected");
    const auto chain=container({master,medium,small},{{"thmb",2,{1}},{"thmb",3,{2}}});
    rejects([&]{cpv::inspect_avif_image_item(chain,2);},"nested thumbnail relation is not selected");
    a=cpv::decode_avif_thumbnail(chain,8);check(!a.embedded,"thumbnail chain preserves primary fallback");
    auto hidden=master;hidden.hidden=true;rejects([&]{cpv::decode_avif_thumbnail(container({hidden,medium},{{"thmb",2,{1}}}),8);},"hidden real primary rejected even with preview");
    auto unknown=medium;unknown.extra.push_back({"zzzz",{1},true});a=cpv::decode_avif_thumbnail(container({master,unknown},{{"thmb",2,{1}}}),8);check(!a.embedded,"unknown essential preview semantics fall back");
    unknown.extra.back().essential=false;a=cpv::decode_avif_thumbnail(container({master,unknown},{{"thmb",2,{1}}}),8);check(a.embedded,"unknown nonessential property follows native policy");
    auto mismatch=medium;++mismatch.width;a=cpv::decode_avif_thumbnail(container({master,mismatch},{{"thmb",2,{1}}}),8);check(!a.embedded,"AV1/ispe mismatch cannot be selected");
    auto corrupt=medium;corrupt.data.resize(13);corrupt.data[8]=4;
    const auto broken=container({master,corrupt},{{"thmb",2,{1}}});
    a=cpv::decode_avif_thumbnail(broken,8);check(!a.embedded&&a.admitted_work_pixels==960,"failed optional entropy decode is charged before fallback");pixels(a.image,32,24);
    cpv::ThumbnailLimits limited;limited.source_pixels=400;
    a=cpv::decode_avif_thumbnail(bytes,9,limited);check(a.embedded,"preview avoids primary decoded-pixel cap");
    failure(cpv::ThumbnailFailure::budget,[&]{cpv::decode_avif_thumbnail(bytes,20,limited);},"primary fallback still enforces raster budget");
    limited.decode_work_pixels=200;failure(cpv::ThumbnailFailure::budget,[&]{cpv::decode_avif_thumbnail(broken,8,limited);},"failed preview cannot reset the work budget");
    limited={};limited.metadata_entries=8;failure(cpv::ThumbnailFailure::budget,[&]{cpv::decode_avif_thumbnail(bytes,8,limited);},"metadata inventory budget");
    failure(cpv::ThumbnailFailure::cancelled,[&]{cpv::decode_avif_thumbnail(bytes,8,{}, {cancelled,nullptr});},"cancellation before parsing");
    auto main_alpha=item(4,0),preview_alpha=item(5,1);main_alpha.extra.push_back({"auxC",alpha(),true});preview_alpha.extra.push_back({"auxC",alpha(),true});
    const auto transparent=container({master,medium,main_alpha,preview_alpha},{{"thmb",2,{1}},{"auxl",4,{1}},{"auxl",5,{2}}});
    a=cpv::decode_avif_thumbnail(transparent,8);check(a.embedded&&a.admitted_work_pixels==384,"independent thumbnail alpha is admitted and charged");pixels(a.image,16,12,true);
    const auto missing_alpha=container({master,medium,main_alpha},{{"thmb",2,{1}},{"auxl",4,{1}}});a=cpv::decode_avif_thumbnail(missing_alpha,8);check(!a.embedded,"preview cannot silently drop primary opacity");pixels(a.image,32,24,true);
    master.extra.push_back({"irot",{1},true});medium.extra.push_back({"irot",{1},true});
    a=cpv::decode_avif_thumbnail(container({master,medium},{{"thmb",2,{1}}}),8);check(a.embedded&&a.image.width==12&&a.image.height==16,"selected native rotation is applied before shared resize");
    check(a.image.pixels[0]==80&&a.image.pixels[(std::size_t(15)*12+11)*4]==120,"independent quarter-turn corner mapping");
    std::cout<<"thumbnail_avif_tests: "<<checks<<" checks PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<"thumbnail_avif_tests: "<<e.what()<<'\n';return 1;}}
