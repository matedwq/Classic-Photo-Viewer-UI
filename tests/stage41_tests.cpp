#include "artwork_test_zip.hpp"
#include "image_decode.hpp"
#include "layers.hpp"
#include "thumbnail_rows.hpp"
#include "thumbnail_decode.hpp"
#include <iostream>
#include <stdexcept>
using namespace cpv;
namespace {
void expect(bool condition,const char* message){
    if(!condition)throw std::runtime_error(message);
}
Bytes stored(const Bytes& input){
    auto n=unsigned(input.size());
    Bytes b{120,1,1};
    word(b,n,2);word(b,~n,2);add(b,input);
    unsigned a=1,c=0;
    for(auto v:input){a=(a+v)%65521;c=(c+a)%65521;}
    be(b,(c<<16)|a);
    return b;
}
void packet(Bytes& doc,const char* name,const Bytes& data,unsigned expanded=0){
    auto header=bytes("PAC ");
    word(header,132+unsigned(data.size()));word(header,expanded?1:0);
    word(header,unsigned(data.size()));word(header,expanded?expanded:unsigned(data.size()));
    header.resize(68);add(header,bytes(name));header.resize(132);
    add(doc,header);add(doc,data);
}
void medibang(){
    auto xml=bytes("<Mdiapp width='3' height='2'><Thumb width='1' height='1' bin='thumb'/>"
        "<Layers><Layer id='0' parentId='1' width='2' height='2' ofsx='1' binType='2' type='32bpp' bin='a'/>"
        "<Layer id='1' type='folder' alpha='127'/><Layer id='2' visible='false'/></Layers></Mdiapp>");
    auto b=bytes("mdipack");b.resize(12);word(b,unsigned(xml.size()));word(b,0);add(b,xml);
    auto start=b.size();
    packet(b,"thumb",stored({34,78,9,255}),4);
    auto prefix=b.size();
    auto z=stored({90,40,10,255,1,2,3,255,4,5,6,0,7,8,9,255});
    Bytes tiles;
    for(auto n:{1,2,0,0,0,int(z.size())})word(tiles,n);
    add(tiles,z);while(tiles.size()%4)tiles.push_back(0);
    packet(b,"a",tiles);
    le(b,16,unsigned(b.size()-start));
    auto cover=layers::mdi_thumbnail(std::span(b).first(prefix));
    expect(cover.width==3&&cover.height==2&&cover.image.pixels==Bytes{34,78,9,255},"PAC prefix");
    ScenePlayback scene(b);
    expect(!scene.preview()&&!scene.saved_composite(),"MDP origin");
    expect(scene.image().pixels==Bytes{0,0,0,0,90,40,10,127,1,2,3,127,
                                     0,0,0,0,0,0,0,0,7,8,9,127},"MDP group and offset");
    le(b,start+16,0);
    le(b,prefix+16,0);
    ScenePlayback implicit(b);
    expect(!implicit.preview()&&implicit.image().pixels==scene.image().pixels,"implicit PAC sizes");
    expect(layers::mdi_thumbnail(std::span(b).first(prefix)).image.width==1,"implicit thumb size");
    le(b,prefix+132+8,12345);
    ScenePlayback fallback(b);
    expect(fallback.preview()&&fallback.image().width==1,"MDP bad tile fallback");
    le(b,start+4,0);
    bool rejected=false;
    try{parse_scene(b);}catch(const std::runtime_error&){rejected=true;}
    expect(rejected,"MDP empty packet");
    auto markup=bytes("<Mdiapp width='2' height='2'><Layers>"
        "<Layer id='1' width='2' height='2' binType='2' type='32bpp' bin='empty'/>"
        "<Layer id='2' width='2' height='2' binType='2' type='32bpp' bin='a'/>"
        "<Layer id='3' width='2' height='2' binType='2' type='32bpp' bin='b' clipping='true' mode='mul'/>"
        "</Layers></Mdiapp>");
    b.resize(12);word(b,unsigned(markup.size()));word(b,0);add(b,markup);
    packet(b,"empty",Bytes(4));packet(b,"a",tiles);packet(b,"b",tiles);
    le(b,16,unsigned(b.size()-20-markup.size()));
    ScenePlayback clipped(b);
    expect(clipped.image().pixels==Bytes{32,6,0,255,0,0,0,255,0,0,0,0,0,0,0,255},"clipping stack");
    markup=bytes("<Mdiapp width='4150' height='4800'><Layers>"
        "<Layer id='1' width='4150' height='4800' binType='2' type='32bpp' bin='a'/>"
        "</Layers></Mdiapp>");
    b.resize(12);word(b,unsigned(markup.size()));word(b,0);add(b,markup);
    packet(b,"a",tiles);le(b,16,unsigned(b.size()-20-markup.size()));
    expect(decode_thumbnail(b,512).bitmap.height==512,"sparse canvas above full raster limit");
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
void sprite_group(){
    Bytes data(144);
    le(data,4,0xa5e0,2);
    for(auto p:{6,8,10})le(data,p,1,2);
    le(data,12,32,2);le(data,14,3);
    le(data,132,0xf1fa,2);le(data,134,5,2);le(data,136,50,2);
    auto chunk=[&](unsigned type,const Bytes& body){
        word(data,unsigned(body.size()+6));word(data,type,2);add(data,body);
    };
    for(auto i:{0,1,2}){
        Bytes layer(18);
        layer[0]=1;layer[2]=i==0;layer[4]=i!=0;layer[12]=i?255:128;
        chunk(0x2004,layer);
    }
    for(unsigned i:{1,2}){
        Bytes cel(24);
        cel[0]=std::uint8_t(i);cel[6]=255;cel[16]=cel[18]=1;
        cel[19+i]=cel[23]=255;
        chunk(0x2005,cel);
    }
    le(data,0,unsigned(data.size()));le(data,128,unsigned(data.size()-128));
    auto image=parse_scene(data).poster(0);
    expect(image.pixels==Bytes{0,255,0,128},"isolated group opacity");
}
void photoshop(){
    for(auto large:{false,true}){
        bool camera=false,merged=true;
        auto file=psd(large,"nvrt",{});
        auto im=decode_for_viewer(file,camera,nullptr,nullptr,&merged);
        expect(!merged&&im.pixels==Bytes{134,232,55,255},"inverted pass-through");
        add(file,{1,2,3});
        im=decode_for_viewer(file,camera,nullptr,nullptr,&merged);
        expect(merged&&im.pixels==Bytes{3,2,1,255},"saved projection");
        expect(decode_image(psd(large,"curv",{0,0,1,0,0,0,2,0,2,0,255,0,0,0,0,0,255})).pixels==
               Bytes{121,23,55,255},"channel curve");
        expect(decode_image(psd(large,"thrs",{0,128})).pixels==Bytes{0,0,0,255},"threshold");
        expect(decode_image(psd(large,"post",{0,2})).pixels==Bytes{0,0,255,255},"posterize");
        expect(decode_image(psd(large,"levl",{0,2,0,0,0,255,0,255,0,0,0,100})).pixels==
               Bytes{134,232,55,255},"levels");
    }
    Bytes d{0,180,0,255},s{90,10,40,255};
    layers::pixel(d.data(),s.data(),255,layers::blend("dkCl"));
    expect(d==s,"whole-colour blend");
}
template<unsigned Step,bool Alpha>
void area(unsigned w,unsigned h,unsigned edge){
    ThumbnailRows stream(w,h,edge,{},{}),reference(w,h,edge,{},{});
    Bytes row(w*Step);
    unsigned state=1;
    for(unsigned y=0;y<h;++y){
        for(auto& v:row){state=state*1664525+1013904223;v=std::uint8_t(state>>24);}
        stream.png_row<Step,Alpha>(row);
        ScopedDecodePolicy scalar({true,true,true});
        reference.append<Step,Alpha>(row);
    }
    auto first=stream.finish(),second=reference.finish();
    expect(first.pixels==second.pixels&&first.has_alpha==second.has_alpha,"PNG area equivalence");
}
}
int main()try{
    medibang();photoshop();sprite_group();
    for(unsigned edge:{96,128,256,512,1024}){
        area<4,true>(1283,1097,edge);
        area<4,false>(1155,1131,edge);
        area<3,false>(1203,1123,edge);
    }
    area<4,true>(311,4093,96);
    std::cout<<"Layer composition, fallback identity and exact streaming thumbnails PASS\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
