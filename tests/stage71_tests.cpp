#include "artwork_test_zip.hpp"
#include "image_decode.hpp"
#include "json_reader.hpp"
#include "layers.hpp"
#include "thumbnail_decode.hpp"
#include <iostream>

namespace {
using namespace cpv;
void check(bool ok,const char* name){
    if(!ok)throw std::runtime_error(name);
}
template<class F> void reject(F f){
    try{f();}catch(const std::runtime_error&){return;}
    throw std::runtime_error("Unexpected acceptance");
}
void pixelProof(const Bytes& b,const Bytes& expected){
    auto image=decode_image(b);
    check(image.width==1&&image.height==1&&image.pixels==expected,"Full image");
    for(auto n:{96,128,256,512,1024})
        check(decode_thumbnail(b,n).bitmap.pixels==expected,"Layer thumbnail");
}
void sai(){
    auto b=bytes("SAI-CANVAS-TYPE0");
    b.resize(64);le(b,20,1);le(b,24,1);le(b,32,2);
    add(b,bytes("layr"));word(b,1);word(b,96);word(b,0);
    add(b,bytes("lpix"));word(b,1);word(b,152);word(b,0);
    add(b,bytes("layr"));word(b,1);word(b,0);word(b,1);
    add(b,bytes("norm"));b.resize(132);word(b,1);word(b,1);
    add(b,bytes("norm"));word(b,100);word(b,65536);
    add(b,bytes("dpcm"));word(b,12);
    add(b,{255,80,0,64,0,32,0,0,0,64,255,241});
    pixelProof(b,{255,128,0,255});
    ScenePlayback scene(b);
    check(!scene.preview()&&!scene.saved_composite(),"Unmerged SAI2");
    b.back()=240;
    reject([&]{decode_image(b);});
    b.back()=241;b[161]=160;le(b,162,300,2);
    reject([&]{decode_image(b);});
}
void clips(){
    layers::Canvas output(2,1,0);
    auto d=output.image.pixels.data();
    const std::uint8_t red[]{0,0,255,128},blue[]{255,0,0,255};
    layers::ClipRun run(output);
    reject([&]{run.begin(true,false,255,layers::Blend::normal);});
    run.begin(false,true,128,layers::Blend::normal);
    run.paint(d,red,128,layers::Blend::normal,false);
    run.begin(true,true,255,layers::Blend::normal);
    run.paint(d,blue,255,layers::Blend::normal,true);
    run.paint(d+4,blue,255,layers::Blend::normal,true);
    run.begin(true,false,255,layers::Blend::normal);
    run.paint(d,red,255,layers::Blend::normal,true);
    run.finish();
    check(d[3]==64&&d[0]==127&&d[2]==128&&!d[7],"Preserve base coverage and apply opacity once");
}
void krita(){
    auto body=bytes("VERSION 2\nTILEWIDTH 64\nTILEHEIGHT 64\nPIXELSIZE 1\nDATA 0\n");
    auto file=zip({{"maindoc.xml",bytes("<IMAGE width='1' height='1'><layers>"
        "<layer nodetype='generatorlayer' generatorname='color' filename='g'/></layers></IMAGE>")},
        {"a/layers/g.pixelselection",body},{"a/layers/g.pixelselection.defaultpixel",{255}},
        {"a/layers/g.filterconfig",bytes("<params><param name=\"color\">#123456</param></params>")}});
    pixelProof(file,{0x56,0x34,0x12,255});
    auto clone=zip({{"maindoc.xml",bytes("<IMAGE width='1' height='1'><layers>"
        "<layer nodetype='clonelayer' clonefromuuid='id'/>"
        "<layer nodetype='shapelayer' filename='a' uuid='id' visible='0'/></layers></IMAGE>")},
        {"a/layers/a.shapelayer/content.svg",bytes("<svg viewBox='0 0 1 1'><rect width='1' height='1' fill='red'/></svg>")}});
    pixelProof(clone,{0,0,255,255});
}
void sketch(){
    auto page=bytes(R"({"_class":"page","layers":[{"_class":"rectangle","frame":{"x":-8,"y":3,"width":6,"height":6},"fixedRadius":2,"style":{"fills":[{"color":{"red":1}}],"borders":[{"position":1,"thickness":1,"color":{"blue":1}}]}}]})");
    auto b=zip({{"document.json",bytes(R"({"pages":[{"_ref":"pages/p"}]})")},
        {"meta.json",bytes("{}")},{"pages/p.json",page}});
    auto image=decode_image(b);
    check(image.width==6&&image.height==6&&image.pixels[3]<255&&
          image.pixels[12]==255&&image.pixels[86]==255,"Free page with rounded border");
    std::string deep(20,'[');deep+="0";deep+=std::string(20,']');
    reject([&]{json::Parser(deep,256).parse();});
    check(json::Parser(deep,256,64,24).parse().array.size()==1,"Separate JSON limits");
}
void photoshop(bool large){
    auto size=[&](Bytes& v,unsigned n){if(large)be(v,0);be(v,n);};
    Bytes records{0,1};
    for(auto n:{0,0,1,1})be(records,n);
    add(records,{0,1,0,0});size(records,3);
    add(records,bytes("8BIMnorm"));add(records,{255,0,0,0});
    be(records,12);records.resize(records.size()+12);add(records,{0,0,79});
    Bytes section;
    size(section,unsigned(records.size()));add(section,records);
    auto file=bytes("8BPS");file.resize(12);file[5]=large?2:1;
    add(file,{0,1});be(file,1);be(file,1);add(file,{0,8,0,8});
    be(file,0);be(file,0);size(file,unsigned(section.size()));add(file,section);
    pixelProof(file,{79,79,79,255});
}
}
int main()try{
    sai();clips();krita();sketch();photoshop(false);photoshop(true);
    std::cout<<"Layer reconstruction and thumbnail checks passed\n";
    return 0;
}catch(const std::exception& e){
    std::cerr<<e.what()<<'\n';
    return 1;
}
