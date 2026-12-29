#include "artwork_test_zip.hpp"
#include "image_decode.hpp"
#include "layers.hpp"
#include "thumbnail_decode.hpp"
#include <iostream>

using namespace cpv;
namespace {
void expect(bool condition,const char* message){
    if(!condition)throw std::runtime_error(message);
}
template<class F> void reject(F fn){
    try{fn();}catch(const std::runtime_error&){return;}
    throw std::runtime_error("Accepted an incomplete artwork");
}
void raster(const Bytes& file,const Bytes& bgra){
    auto full=decode_image(file);
    expect(full.width==1&&full.height==1&&full.pixels==bgra,"Layer colour");
    for(unsigned n:{96,128,256,512,1024})
        expect(decode_thumbnail(file,n).bitmap.pixels==bgra,"Layer thumbnail");
}
Bytes photoshop(bool large,unsigned mode,unsigned depth,std::vector<Bytes> planes){
    auto length=[&](Bytes& dest,unsigned n){if(large)be(dest,0);be(dest,n);};
    Bytes rec{0,1};
    for(unsigned i:{0,0,1,1})be(rec,i);
    auto count=std::uint8_t(planes.size());
    add(rec,{0,count});
    for(std::uint8_t i=0;i<count;++i){
        add(rec,{0,i});
        length(rec,2+unsigned(planes[i].size()));
    }
    add(rec,bytes("8BIMnorm"));add(rec,{255,0,0,0});be(rec,12);rec.resize(rec.size()+12);
    for(auto& p:planes){add(rec,{0,0});add(rec,p);}
    Bytes section;
    if(depth==32){
        length(section,0);be(section,0);
        add(section,bytes("8BIMLr32"));
    }
    length(section,unsigned(rec.size()));add(section,rec);
    auto file=bytes("8BPS");file.resize(12);file[5]=large?2:1;
    add(file,{0,count});be(file,1);be(file,1);
    add(file,{0,std::uint8_t(depth),0,std::uint8_t(mode)});
    be(file,0);be(file,0);length(file,unsigned(section.size()));add(file,section);
    return file; // No merged planes or embedded JPEG.
}
void krita(std::string model,Bytes bg,Bytes expected){
    std::string xml="<IMAGE width='1' height='1'><layers><layer nodetype='paintlayer' "
        "filename='l' colorspacename='"+model+"'/></layers></IMAGE>";
    auto body=bytes("VERSION 2\nTILEWIDTH 64\nTILEHEIGHT 64\nPIXELSIZE "+std::to_string(bg.size())+"\nDATA 0\n");
    raster(zip({{"maindoc.xml",bytes(xml)},{"test/layers/l",body},
                {"test/layers/l.defaultpixel",bg}}),expected);
}
void sketch(){
    auto doc=[](std::string child){
        return zip({{"document.json",bytes(R"({"pages":[{"_ref":"pages/p"}]})")},
                {"meta.json",bytes("{}")},
                {"pages/p.json",bytes(R"({"_class":"page","layers":[{"_class":"artboard","frame":{"width":2,"height":1},"hasBackgroundColor":true,"backgroundColor":{"blue":1},"layers":[)"+child+"]}]}")}});
    };
    auto b=doc(R"({"_class":"group","frame":{"x":1},"layers":[{"_class":"rectangle","frame":{"width":1,"height":1},"style":{"fills":[{"color":{"red":1}}]}}]})");
    auto board=parse_scene(b);
    expect(!board.preview&&board.info.format=="Sketch","Artboard selection");
    expect(board.poster(0).pixels==Bytes{255,0,0,255,0,0,255,255},"Artboard coordinates");
    expect(decode_thumbnail(b,96).bitmap.pixels==board.poster(0).pixels,"Sketch poster");
    for(auto kind:{"0","1"}){
        std::string page=R"({"_class":"page","layers":[{"_class":"artboard","frame":{"width":5,"height":4},"layers":[{"_class":"bitmap","frame":{"x":1,"y":1,"width":3,"height":2},"image":{"_ref":"images/a.png"},"style":{"blur":{"isEnabled":true,"radius":1,"type":)";
        page+=kind;page+="}}}]}]}";
        auto blurred=zip({{"document.json",bytes(R"({"pages":[{"_ref":"pages/a"}]})")},
                          {"meta.json",bytes("{}")},{"pages/a.json",bytes(page)},{"images/a.png",png()}});
        auto layer=decode_image(blurred);
        expect(layer.width==5&&layer.height==4&&layer.pixels[23],"Bitmap halo");
        // Display pixels are straight BGRA. The shell uses premultiplied BGRA.
        for(std::size_t i=0;i<layer.pixels.size();i+=4)
            for(unsigned k=0;k<3;++k)
                layer.pixels[i+k]=std::uint8_t((layer.pixels[i+k]*layer.pixels[i+3]+127)/255);
        expect(layer.pixels==decode_thumbnail(blurred,256).bitmap.pixels,"Thumbnail coverage");
    }
    reject([&]{auto bad=doc(R"({"_class":"text","frame":{"width":1,"height":1}})");decode_image(bad);});
}
void sai(){
    // A single blue sample. B = +255 (15 bits), G and R = zero (two bits each).
    auto file=bytes("SAI-CANVAS-TYPE0");file.resize(64);
    le(file,20,1);le(file,24,1);le(file,32,1);
    add(file,bytes("intg"));word(file,0);word(file,80);word(file,0);
    add(file,bytes("dpcm"));word(file,5);add(file,{255,0,16,128,2,255,1});
    raster(file,{255,0,0,255});
    ScenePlayback p(file);
    expect(p.saved_composite()&&!p.preview(),"SAI2 composite classification");
    file[90]=128;file[91]=253; // zero run exceeds tile width
    reject([&]{decode_image(file);});
    file.resize(91);
    reject([&]{decode_image(file);});
}
}
int main()try{
    for(bool large:{false,true}){
        raster(photoshop(large,4,8,{{255},{0},{64},{128}}),{32,0,128,255});
        raster(photoshop(large,4,16,{{255,255},{0,0},{0,0},{128,128}}),{0,0,128,255});
        raster(photoshop(large,9,8,{{255},{128},{128}}),{255,255,255,255});
        raster(photoshop(large,3,32,{{63,128,0,0},{63,0,0,0},{0,0,0,0}}),{0,188,255,255});
    }
    krita("RGBA16",{0,0,128,128,255,255,255,255},{0,128,255,255});
    krita("RGBAF16",{0,60,0,56,0,0,0,60},{0,188,255,255});
    krita("GRAYA",{58,255},{58,58,58,255});
    sketch();sai();
    std::cout<<"Stage 62 artwork without previews passed\n";
    return 0;
}catch(const std::exception& e){
    std::cerr<<e.what()<<'\n';
    return 1;
}
