#include "artwork_test_zip.hpp"
#include "decode_policy.hpp"
#include "image_decode.hpp"
#include "png.hpp"
#include "scene.hpp"
#include "thumbnail_decode.hpp"
#include <bit>
#include <iostream>
#include <source_location>
#include <stdexcept>

namespace {
using namespace cpv;
void check(bool ok,std::source_location loc=std::source_location::current()){
    if(!ok)throw std::runtime_error("Stage 92 check at line "+std::to_string(loc.line()));
}
template<class F> void reject(F f){
    try{f();}catch(const std::runtime_error&){return;}
    check(false);
}
Bytes psd(bool large,std::string_view operation,Bytes params){
    Bytes records{0,4};
    auto size=[&](Bytes& dest,unsigned n){if(large)be(dest,0);be(dest,n);};
    auto layer=[&](bool base,std::string_view tag,Bytes data){
        for(auto n:{0,0,int(base),int(base)})be(records,n);
        add(records,{0,std::uint8_t(base?3:0)});
        if(base)for(unsigned i=0;i<3;++i){add(records,{0,std::uint8_t(i)});size(records,3);}
        add(records,bytes("8BIMnorm"));add(records,{255,0,0,0});
        Bytes extra(12);
        if(!tag.empty()){
            add(extra,bytes("8BIM"));add(extra,bytes(tag));be(extra,unsigned(data.size()));add(extra,data);
        }
        be(records,unsigned(extra.size()));add(records,extra);
    };
    layer(true,"",{});
    layer(false,"lsct",{0,0,0,3});
    layer(false,operation,params);
    auto group=Bytes{0,0,0,1};add(group,bytes("8BIMpass"));
    layer(false,"lsct",group);
    add(records,{0,0,200,0,0,23,0,0,121});
    Bytes section;size(section,unsigned(records.size()));add(section,records);be(section,0);
    auto file=bytes("8BPS");file.resize(12);file[5]=large?2:1;
    add(file,{0,3});be(file,1);be(file,1);add(file,{0,8,0,3});
    be(file,0);be(file,0);size(file,unsigned(section.size()));add(file,section);add(file,{0,0});
    return file;
}
Bytes sketch(std::string layers){
    return zip({{"document.json",bytes(R"({"pages":[{"_ref":"pages/p"}]})")},
        {"meta.json",bytes("{}")},{"pages/p.json",bytes("{\"_class\":\"page\",\"layers\":["+layers+"]}")}});
}
void designs(){
    for(bool large:{false,true}){
        Bytes params(100);params[1]=2;
        auto apply=[&]{return decode_image(psd(large,"hue2",params)).pixels;};
        check(apply()==Bytes{121,23,200,255});
        params[11]=120;
        check(apply()==Bytes{23,200,121,255});
        params[15]=100;
        check(apply()==Bytes{255,255,255,255});
        params[11]=181;reject(apply);
    }
    auto triangle=sketch(R"({"_class":"shapePath","isClosed":true,
        "frame":{"width":32,"height":32},"style":{"fills":[{"color":{"red":1}}]},
        "points":[{"point":"{0,0}","hasCurveFrom":true,"curveFrom":"{0.25,0}"},
        {"point":"{1,0}","hasCurveTo":true,"curveTo":"{0.75,0}"},{"point":"{0,1}"}]})");
    auto t=decode_image(triangle);
    check(t.width==32&&t.height==32&&t.pixels[2]==255&&t.pixels[3]==255&&!t.pixels.back());
    auto small=decode_thumbnail(triangle,16);
    check(small.bitmap.width==16&&small.bitmap.pixels[3]==255&&!small.bitmap.pixels.back());
}
void checksum(){
    Bytes b(65548);unsigned x=29;
    for(auto& v:b){x=x*1664525u+1013904223u;v=std::uint8_t(x>>17);}
    for(unsigned n:{0,3,511,512,2047,2048,2049,4103,65536}){
        auto s=std::span(b).subspan(3,n);
        check(image_crc32(s)==thumbnail_fixture::crc(s));
    }
}
struct Record {
    Bytes b{'R','I','V','E',7,0,0,0};
    void var(unsigned n){while(n>=128){b.push_back(std::uint8_t(n|128));n>>=7;}b.push_back(std::uint8_t(n));}
    void real(unsigned k,float x){var(k);word(b,std::bit_cast<unsigned>(x));}
    void start(unsigned w,unsigned h){var(1);real(7,float(w));real(8,float(h));var(0);}
    void node(unsigned type,unsigned parent){var(type);var(5);var(parent);}
    void text(std::string_view v){var(unsigned(v.size()));add(b,bytes(v));}
};
void rive(){
    Record r;
    auto data=thumbnail_fixture::png();
    r.var(105);r.var(0);r.var(106);r.var(212);r.var(unsigned(data.size()));add(r.b,data);r.var(0);
    r.start(3,2);r.node(100,0);r.var(206);r.var(0);r.real(380,0);r.real(381,0);r.var(0);
    auto scene=parse_scene(r.b);
    auto frame=scene.draw(0,0);
    check(frame.width==3&&frame.height==2&&frame.pixels[2]==255&&frame.pixels[3]==255);
    check(!frame.pixels[7]&&frame.pixels[11]==128);
    check(decode_thumbnail(r.b,96).bitmap.width==3);
    r.b.pop_back();
    reject([&]{parse_scene(r.b);});
    Record t;
    t.start(80,32);t.node(134,0);t.var(0);t.node(135,1);
    t.var(268);t.text("R<&>");t.var(272);t.var(3);t.var(0);
    t.node(137,1);t.real(274,18);t.var(0);
    t.node(20,3);t.var(0);t.node(18,4);t.var(37);word(t.b,0xffff0000u);t.var(0);
    auto textFrame=parse_scene(t.b).draw(0,0);
    check(std::count(textFrame.pixels.begin(),textFrame.pixels.end(),255)>12);
    Record empty;empty.start(64,64);empty.node(2,0);empty.var(0);
    reject([&]{parse_scene(empty.b).draw(0,0);});
}
}
int main(){
    try{checksum();designs();rive();}
    catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
    std::cout<<"Layer reconstruction, Rive assets and checksums passed\n";
}
