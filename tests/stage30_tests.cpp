#include "apng_playback.hpp"
#include "layers.hpp"
#include "deflate.hpp"
#include "image_decode.hpp"
#include "scene.hpp"
#include "svg.hpp"
#include "thumbnail_decode.hpp"
#include "thumbnail_test_fixtures.hpp"
#include <iostream>
#include <stdexcept>
#include <string>
using namespace thumbnail_fixture;
using namespace cpv;
namespace {
void expect(bool ok, const char *why) {
    if (!ok)
        throw std::runtime_error(why);
}
Bytes bytes(std::string_view s) {
    return {s.begin(), s.end()};
}
void add(Bytes &dest, const Bytes &src) {
    dest.insert(dest.end(), src.begin(), src.end());
}
void word(Bytes &dest, unsigned x, unsigned n = 4) {
    auto i = dest.size();
    dest.resize(i + n);
    le(dest, i, x, n);
}
Bytes zip(const std::vector<std::pair<std::string,Bytes>>& items) {
    unsigned count = 0;
    Bytes b, central;
    auto file = [&](std::string path, const Bytes &payload) {
        ++count;
        auto offset = b.size();
        Bytes h(26);
        le(h, 0, 20, 2);
        le(h, 10, crc(payload));
        le(h, 14, unsigned(payload.size()));
        le(h, 18, unsigned(payload.size()));
        le(h, 22, unsigned(path.size()), 2);
        word(b, 0x04034b50);
        add(b, h);
        add(b, bytes(path));
        add(b, payload);
        word(central, 0x02014b50);
        word(central, 20, 2);
        add(central, h);
        central.resize(central.size() + 10);
        word(central, unsigned(offset));
        add(central, bytes(path));
    };
    for(const auto& item:items)file(item.first,item.second);
    unsigned pos = unsigned(b.size());
    add(b, central);
    word(b, 0x06054b50);
    word(b, 0);
    word(b, count * 65537);
    word(b, unsigned(central.size()));
    word(b, pos);
    word(b, 0, 2);
    return b;
}
void ora(){
    for(auto maskin:{false,true}){
        std::string op=maskin?"dst-in":"dst-out";
        auto doc=zip({{"mimetype",bytes("image/openraster")},
          {"stack.xml",bytes("<image w='3' h='2'><stack><layer src='top.png' x='1' composite-op='svg:"+op+"'/><layer src='base.png'/></stack></image>")},
          {"top.png",png()},{"base.png",png()}});
        auto im=decode_image(doc);
        auto th=decode_thumbnail(doc,256);
        expect(im.width==3&&im.height==2,"ORA size");
        expect(th.bitmap.width==3&&th.bitmap.height==2,"ORA thumbnail");
        expect(im.pixels[3]==(maskin?0:255)&&im.pixels[11]==(maskin?0:128),"ORA clipped mask");
        expect(im.pixels[19]==(maskin?128:127),"ORA soft mask");
    }
}
void mask(){
    for(unsigned inv=0;inv<=1;++inv){
        Bytes path;
        be(path,3);be(path,inv);
        path.resize(34);path[11]=4;
        for(auto coord:{0,1,3,2}){
            add(path,{0,1});
            for(unsigned k=0;k<3;++k){be(path,(coord&2)?1<<24:0);be(path,(coord&1)?1<<23:0);}
        }
        if(inv)add(path,{0,0}); // Padded path records in a tagged block.
        Bytes extra(12);
        add(extra,bytes("8BIMvmsk"));be(extra,unsigned(path.size()));add(extra,path);
        Bytes record{0,1};
        for(auto v:{0,0,2,4})be(record,v);
        add(record,{0,3});
        for(unsigned i=0;i<3;++i){add(record,{0,std::uint8_t(i)});be(record,10);}
        add(record,bytes("8BIMnorm"));add(record,{255,0,0,0});
        be(record,unsigned(extra.size()));add(record,extra);
        for(unsigned i=0;i<3;++i){add(record,{0,0});record.resize(record.size()+8,255);}
        Bytes section;be(section,unsigned(record.size()));add(section,record);be(section,0);
        auto im=layers::photoshop_layers(section,4,2,8,3,false,0);
        for(unsigned i=0;i<8;++i)expect(im.pixels[i*4+3]==((i%4<2)^inv?255:0),"PSD vector mask");
    }
}
void smil(){
    for(std::string mode:{"linear","discrete"})for(auto repeat:{"indefinite","2.5"})for(auto start:{"0s","147ms","-60ms"}){
        for(auto k:{""," keyTimes='0;0.1;0.6;1'"}){
            auto data=bytes("<svg width='16' height='8'><g><animateTransform type='translate' attributeName='transform' begin='"+std::string(start)+
                "' values='0;0;4;8' dur='337ms' calcMode='"+mode+"' fill='freeze' repeatCount='"+repeat+"'"+k+"/>"
                "<rect width='3' height='8' fill='black'/></g></svg>");
            Image im;read_svg(data,&im,0);
            SvgPlayback play(data,std::move(im));
            for(unsigned i=1;i<=37;++i){
                Image frame;
                bool active;
                read_svg(data,&frame,0,i*40,&active);
                expect(play.advance()&&play.image().pixels==frame.pixels&&play.finished()!=active,"SVG phase");
                if(!active)break;
            }
        }
    }
}
void timeline(){
    Apng a;a.width=2;a.height=1;a.plays=2;
    for(unsigned i=0;i<3;++i){
        ApngFrame frame;
        frame.image={2,1,{std::uint8_t(i),0,0,0,1,2,3,255}};
        frame.dispose=ApngDispose(i);
        a.frames.push_back(frame);
    }
    ApngPlayback player(a);
    for(unsigned i=0;i<6;++i){
        expect(player.image().pixels==a.frames[i%3].image.pixels,"APNG direct frame");
        expect(player.advance()==(i!=5),"finite animation");
    }
    ApngCanvas canvas(2,1);
    canvas.show(a.frames[0]);
    canvas.show(a.frames[2]);
    canvas.show(a.frames[2]);
    ApngFrame patch;patch.image={1,1,{7,8,9,11}};patch.x=1;
    expect(canvas.show(patch).pixels==Bytes{0,0,0,0,7,8,9,11},"APNG saved background");
    auto data=bytes("<svg width='16' height='8'><rect width='3' height='8'>"
        "<animate attributeName='x' values='0;0;5;9' calcMode='discrete' dur='400ms' repeatCount='indefinite'/>"
        "<animate attributeName='fill' begin='240ms' from='red' to='blue' dur='240ms' fill='freeze'/>"
        "</rect></svg>");
    Image first;
    read_svg(data,&first,0);
    SvgPlayback slide(data,std::move(first));
    for(unsigned i=1;i<=33;++i){
        Image sample;
        read_svg(data,&sample,0,i*40);
        expect(slide.advance() && slide.image().pixels==sample.pixels,"SVG changed interval");
    }
    auto anim=bytes(R"({"w":8,"h":4,"ip":0,"op":8,"fr":30,"layers":[{"ty":1,"ks":{"p":{"k":[{"t":0,"s":[0,0]},{"t":6,"s":[6,0]}]}},"sw":2,"sh":4,"sc":"#ff0000"}]})");
    ScenePlayback lottie(anim);
    auto oracle=parse_scene(anim);
    for(unsigned i=1;i<=17;++i)
        expect(lottie.advance()&&lottie.image().pixels==oracle.draw(i%8,0).pixels,"Lottie tween");
}
void archive(){
    auto text=[](std::string s){
        Bytes b;
        if(s.size()>=15)b={0x5f,0x10,std::uint8_t(s.size())};
        else b.push_back(std::uint8_t(80+s.size()));
        add(b,bytes(s));
        return b;
    };
    std::string id="12345678-1234-1234-1234-123456789abc";
    std::vector<Bytes> objects{{0xd2,1,2,3,4},text("$objects"),text("$top"),
        {0xa4,7,8,9,10},{0xd1,5,6},text("root"),{0x80,0},
        {0xd2,11,12,13,14},text("{2, 1}"),{0xd1,15,16},text(id),
        text("size"),text("composite"),{0x80,1},{0x80,2},text("UUID"),{0x80,3}};
    Bytes plist=bytes("bplist00"),index;
    for(auto& item:objects){index.push_back(std::uint8_t(plist.size()));add(plist,item);}
    auto offset=plist.size();
    add(plist,index);
    Bytes trailer(32);
    trailer[6]=trailer[7]=1;trailer[15]=std::uint8_t(index.size());trailer[31]=std::uint8_t(offset);
    add(plist,trailer);
    Bytes lzo{25,32,0,0,128,0,127,0,255,17,0,0};
    Bytes lz4=bytes("bv41");word(lz4,8);word(lz4,9);lz4.push_back(128);
    lz4.insert(lz4.end(),lzo.begin()+1,lzo.end()-3);
    add(lz4,bytes("bv4$"));
    for(bool modern:{false,true}){
        auto tile=id+(modern?"/0~0.lz4":"/0~0.chunk");
        auto doc=zip({{"Document.archive",plist},{tile,modern?lz4:lzo}});
        ScenePlayback player(doc);
        expect(player.saved_composite()&&!player.preview(),"composite without Quick Look");
        expect(player.image().pixels==Bytes{0,0,64,128,0,127,0,255},"tile colour or alpha");
        expect(decode_thumbnail(doc,64).bitmap.width==2,"tile thumbnail");
    }
    auto doc=zip({{"Document.archive",plist},{id+"/0~0.lz4",{0,0,0}},{"QuickLook/Thumbnail.png",png()}});
    expect(ScenePlayback(doc).preview(),"bad LZ4 must retain preview status");
}
void photoshop(){
    // A one-pixel RGB layer, 50% mask density over black and a red overlay.
    Bytes extra;be(extra,20);
    for(auto v:{0,0,1,1})be(extra,v);
    add(extra,{255,16,1,128});
    be(extra,0);be(extra,0);
    add(extra,bytes("8BIMlrFX"));be(extra,50);
    add(extra,{0,0,0,1});add(extra,bytes("8BIMsofi"));be(extra,34);
    be(extra,2);add(extra,bytes("8BIMnorm"));
    add(extra,{0,0,255,255,0,0,0,0,0,0,255,1});
    extra.resize(extra.size()+10);
    Bytes record{0,1};
    for(auto v:{0,0,1,1})be(record,v);
    add(record,{0,4});
    for(unsigned id:{0u,1u,2u,65534u}){
        add(record,{std::uint8_t(id>>8),std::uint8_t(id)});
        be(record,3);
    }
    add(record,bytes("8BIMnorm"));add(record,{255,0,0,0});
    be(record,unsigned(extra.size()));add(record,extra);
    for(unsigned i=0;i<4;++i)add(record,{0,0,0});
    Bytes section;be(section,unsigned(record.size()));add(section,record);be(section,0);
    auto image=layers::photoshop_layers(section,1,1,8,3,false,0);
    expect(image.pixels==Bytes{0,0,255,127},"Photoshop density and colour overlay");
    auto psd=bytes("8BPS");psd.resize(12);psd[5]=1;
    add(psd,{0,3});be(psd,1);be(psd,1);add(psd,{0,8,0,3});
    be(psd,0);be(psd,0);be(psd,unsigned(section.size()));add(psd,section);add(psd,{0,0});
    expect(decode_image(psd).pixels==image.pixels,"truncated compatibility image");
}
void corel(){
    Bytes b=bytes("CPT9FILE");b.resize(512);
    le(b,40,3);le(b,52,60);le(b,60,88);le(b,68,156);le(b,76,344);
    for(auto p:{88,156,344})for(auto j:{0,4,8,12})le(b,p+j,1);
    le(b,180,8);le(b,172,24);le(b,188,72);le(b,220,8);le(b,228,0x6f696e66);le(b,268,100);
    le(b,288,310);le(b,292,16);le(b,310,4);b[322]=14;b[323]=35;b[324]=50;
    le(b,368,4);le(b,360,8);le(b,376,8);le(b,412,444);le(b,416,16);le(b,444,4);b[456]=127;
    ScenePlayback player(b);
    expect(!player.saved_composite()&&player.image().pixels==Bytes{14,35,50,127},"CPT masked object");
}
}
int main()try{
    timeline();archive();photoshop();corel();ora();mask();smil();
    return 0;
}catch(const std::exception& e){
    std::cerr<<e.what()<<'\n';
    return 1;
}
