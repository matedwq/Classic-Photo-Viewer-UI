#include "artwork_test_zip.hpp"
#include "apng_canvas.hpp"
#include "gif_playback.hpp"
#include "image_decode.hpp"
#include "scientific.hpp"
#include "thumbnail_decode.hpp"
#include <iostream>
#include <stdexcept>

namespace {
using namespace cpv;
void expect(bool ok,const char* what){if(!ok)throw std::runtime_error(what);}
template<class F> void rejects(F f){
    try{f();}catch(const std::exception&){return;}
    throw std::runtime_error("invalid data accepted");
}
const Bytes ramp{0,0,0,255,255,255,255,255};
void checkImage(const Bytes& data,const Bytes& expected){
    expect(decode_image(data).pixels==expected,"display pixels");
    for(unsigned edge:{96,128,256,512,1024})
        expect(decode_thumbnail(data,edge).bitmap.pixels==expected,"thumbnail pixels");
}
void nikon(){
    Bytes b,map;
    auto put64=[](Bytes& v,unsigned x){word(v,x);word(v,0);};
    auto put=[&](std::string name,const Bytes& v){
        add(map,bytes(name));put64(map,unsigned(b.size()));put64(map,unsigned(v.size()));
        word(b,0x0abeceda);word(b,unsigned(name.size()));put64(b,unsigned(v.size()));add(b,bytes(name));add(b,v);
    };
    put("ND2 FILE SIGNATURE CHUNK NAME01!",bytes("Ver2.1"));
    std::string xml="<variant version=\"1.0\">";
    auto field=[&](std::string key,unsigned x){
        xml+="<"+key+" runtype=\"lx_uint32\" value=\""+std::to_string(x)+"\"/>";
    };
    field("uiWidth",2);field("uiHeight",1);field("uiWidthBytes",6);
    field("uiComp",2);field("uiBpcInMemory",8);field("uiBpcSignificant",8);
    field("uiSequenceCount",2);field("eCompression",0);
    put("ImageAttributes!",bytes(xml+"</variant>"));
    for(auto i:{1,0}){
        Bytes data(8);
        add(data,deflate::encode_zlib(i?Bytes{255,0,0,255,32,16}:Bytes{0,255,255,0,32,16}));
        put("ImageDataSeq|"+std::to_string(i)+"!",data);
    }
    unsigned at=unsigned(b.size());
    auto footer=bytes("ND2 CHUNK MAP SIGNATURE 0000001!");
    add(map,footer);put64(map,at);
    Bytes entries=map;
    put("ND2 FILEMAP SIGNATURE NAME 0001!",entries);
    checkImage(b,ramp);
    auto volume=parse_scene(b);
    expect(volume.pages==4&&volume.draw(1,0).pixels[0]==255&&volume.draw(2,0).pixels[0]==255&&
           volume.draw(3,0).pixels==ramp,"ND2 numeric order and channel extraction");
    rejects([&]{volume.draw(4,0);});
    auto owner=std::make_shared<Bytes>(b);
    std::weak_ptr<Bytes> lifetime=owner;
    TiffInput stream{owner->size(),owner.get(),[](void* ptr,std::uint64_t at,std::span<std::uint8_t> dest){
        auto& src=*static_cast<Bytes*>(ptr);
        expect(at<=src.size()&&dest.size()<=src.size()-at,"stack input range");
        std::copy_n(src.data()+at,dest.size(),dest.begin());
    }};
    auto book=ScenePlayback::microscopy(stream,owner);
    owner.reset();
    expect(!lifetime.expired()&&book&&book->pages()==4&&book->page(3).pixels==ramp,"owned stack file");
    book.reset();
    expect(lifetime.expired(),"stack file released");
    b.back()=255;rejects([&]{parse_scene(b);});
    b.back()=0;b.resize(b.size()-11);rejects([&]{parse_scene(b);});
}
void astronomy(){
    auto xml=bytes("<xisf version='1.0'><Image geometry='2:1:1' sampleFormat='Complex32' location='inline:hex' "
                   "bounds='0:5'>00000000000000000000404000008040</Image></xisf>");
    auto x=bytes("XISF0100");word(x,unsigned(xml.size()));word(x,0);add(x,xml);
    checkImage(x,ramp);
    Bytes fits;
    auto hdu=[&](std::initializer_list<std::string> cards){
        for(auto card:cards){card.resize(80,' ');add(fits,bytes(card));}
        fits.resize((fits.size()+2879)/2880*2880,' ');
    };
    hdu({"SIMPLE  = T","BITPIX  = 8","NAXIS   = 0","END"});
    hdu({"XTENSION= 'BINTABLE'","BITPIX  = 8","NAXIS   = 2","NAXIS1  = 8","NAXIS2  = 1",
         "PCOUNT  = 16","TTYPE1  = 'COMPRESSED_DATA'","TFORM1  = '1PI'","ZIMAGE  = T","ZBITPIX = 16",
         "ZNAXIS  = 1","ZNAXIS1 = 2","ZCMPTYPE= 'PLIO_1'","END"});
    be(fits,8);be(fits,0);add(fits,{0,0,0,7,255,156,0,8,0,0,0,0,0,0,0x50,2});
    checkImage(fits,ramp);
    fits.back()=3;rejects([&]{decode_image(fits);});
}
void medical(){
    Bytes b(128);add(b,bytes("DICM"));
    auto tag=[&](unsigned g,unsigned id,std::string vr,Bytes v){
        word(b,g,2);word(b,id,2);add(b,bytes(vr));word(b,unsigned(v.size()),2);add(b,v);
    };
    auto uid=bytes("1.2.840.10008.1.2.8.1");uid.push_back(0);tag(2,16,"UI",uid);
    tag(40,2,"US",{1,0});tag(40,4,"CS",bytes("MONOCHROME2 "));
    tag(40,16,"US",{1,0});tag(40,17,"US",{2,0});
    tag(40,256,"US",{1,0});tag(40,257,"US",{1,0});tag(40,258,"US",{0,0});
    word(b,0x00107fe0);add(b,{'O','B',0,0});word(b,~0u);
    word(b,0xe000fffe);word(b,0);
    auto z=deflate::encode_zlib(Bytes{2});
    Bytes raw(z.begin()+2,z.end()-4);if(raw.size()&1)raw.push_back(0);
    word(b,0xe000fffe);word(b,unsigned(raw.size()));add(b,raw);
    word(b,0xe0ddfffe);word(b,0);
    checkImage(b,ramp);
}
void texture(){
    auto dds=bytes("DDS ");dds.resize(148);le(dds,4,124);
    dds[12]=1;dds[16]=2;dds[76]=32;dds[80]=4;le(dds,84,0x30315844);
    dds[128]=30;dds[132]=3;dds[140]=1;
    add(dds,{3,2,1,255,4,5,6,255});
    checkImage(dds,{1,2,3,255,6,5,4,255});
    Bytes ktx{171,75,84,88,32,50,48,187,13,10,26,10};
    ktx.resize(120);ktx[12]=24;ktx[16]=1;ktx[20]=2;ktx[24]=1;ktx[36]=ktx[40]=1;
    ktx[48]=104;ktx[52]=16;ktx[80]=120;ktx[88]=ktx[96]=6;
    add(ktx,{128,0,127,127,129,0});
    checkImage(ktx,{255,128,0,255,128,0,255,255});
}
void animation(){
    Gif g;g.width=2;g.height=1;g.loop_count=0;
    for(unsigned i=0;i<4;++i){
        GifFrame f;f.image.width=2;f.image.height=1;f.indices={0,1};
        f.palette={{uint8_t(i),3,5,255},{11,15,31,255}};
        g.frames.push_back(std::move(f));
    }
    GifPlayback play(std::move(g));
    auto first=play.indexed_surface();
    expect(first&&play.advance(),"GIF frame owner");
    auto next=play.indexed_surface();
    for(unsigned i=2;i<14;++i)expect(play.advance()&&play.image().pixels[0]==i%4,"GIF loop");
    expect(first->pixels[0]==0&&next->pixels[0]==1,"immutable indexed surfaces");

#ifdef __APPLE__
    auto saved=play.indexed_surface();
    for(int i=0;i<4;++i)expect(play.advance(),"GIF repeated advance");
    expect(saved&&saved==play.indexed_surface(),"retained GIF cycle");
#endif
    ApngCanvas canvas(259,1);
    ApngFrame f;f.image={259,1,Bytes(259*4,255)};
    canvas.show(f);f.blend=ApngBlend::over;
    for(unsigned i=0;i<259;++i){
        f.image.pixels[4*i]=uint8_t(i*17);
        f.image.pixels[4*i+3]=uint8_t(i);
    }
    auto& out=canvas.show(f);
    for(unsigned i=0;i<259;++i){
        unsigned a=i&255;
        expect(out.pixels[4*i]==((i*17%256)*a+255*(255-a)+127)/255,"rounded source over");
    }
    for(unsigned w:{1,3,4,15,16,17,65,259}){
        Bytes image{137,80,78,71,13,10,26,10},head,rows,expected;
        be(head,w);be(head,5);add(head,{8,6,0,0,0});chunk(image,"IHDR",head);
        for(unsigned filter:{1,1,2,1,4}){
            rows.push_back(uint8_t(filter));
            for(unsigned i=0;i<w;++i){
                if(filter==1)add(rows,{1,3,7,uint8_t(i?0:255)});
                else add(rows,{0,0,0,0});
                add(expected,{uint8_t((i+1)*7),uint8_t((i+1)*3),uint8_t(i+1),255});
            }
        }
        chunk(image,"IDAT",deflate::encode_zlib(rows));chunk(image,"IEND",{});
        expect(decode_image(image).pixels==expected,"Sub to vertical filters");
    }
}
}
int main()try{
    nikon();astronomy();medical();texture();animation();
    std::cout<<"Stage 54 microscopy, science, textures and animation passed\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
