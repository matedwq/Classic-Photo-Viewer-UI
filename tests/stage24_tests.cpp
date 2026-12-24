#include "scene.hpp"
#include "svg.hpp"
#include "thumbnail_decode.hpp"
#include "deflate.hpp"
#include <algorithm>
#include <iostream>
#include <stdexcept>
using namespace cpv;
using V=std::vector<std::uint8_t>;
static V text(std::string_view s){return {s.begin(),s.end()};}
static void put(V& b,unsigned p,unsigned v,bool big=false,unsigned n=4){
    for(unsigned j=0;j<n;++j)b.at(p+j)=std::uint8_t(v>>(8*(big?n-1-j:j)));
}
static void check(bool b){if(!b)throw std::runtime_error("unexpected pixels or geometry");}
static void rejects(const V& b){
    try{decode_extra(b);}catch(const std::runtime_error&){return;}
    throw std::runtime_error("unexpected success");
}
static void stills(){
    auto m=text("id=ImageMagick class=DirectClass columns=2 rows=1 depth=16 colorspace=sRGB\n\f\n:\032");
    m.insert(m.end(),{255,255,0,0,0,0,0,0,128,128,0,0});
    auto im=decode_extra(m);
    check(im.width==2&&im.pixels==V({0,0,255,255,0,128,0,255}));
    check(decode_thumbnail(m,256).bitmap.pixels==im.pixels);
    m.pop_back();rejects(m);
    auto p=text("id=ImageMagick class=PseudoClass colors=2 columns=3 rows=1 depth=8 compression=RLE\n:\032");
    p.insert(p.end(),{255,0,0,0,0,255,1,2});
    check(decode_extra(p).pixels[8]==255);
    p.back()=3;rejects(p);
    auto z=text("id=ImageMagick columns=2 rows=1 depth=8 compression=Zip colorspace=Gray class=DirectClass\n:\032");
    auto packed=deflate::encode_zlib(V{11,73});
    z.insert(z.end(),{0,0,0,std::uint8_t(packed.size())});
    z.insert(z.end(),packed.begin(),packed.end());
    check(decode_extra(z).pixels[4]==73);
    auto old=text("Id=ImageMagick Class=DirectClass Columns=1 Rows=1 Depth=8 Profile-icm=4 Colorspace=YCbCr\n:\032");
    old.insert(old.end(),{0,0,0,4,77,128,128});
    check(decode_extra(old).pixels==V({77,77,77,255}));
    old.pop_back();rejects(old);
    V q(94);
    put(q,0,94,true);put(q,4,0x69647363,true);put(q,8,86,true);
    put(q,12,0x72617720,true);put(q,40,2,true,2);put(q,42,1,true,2);put(q,90,24,true,2);
    q.insert(q.end(),{0,0,0,14,'i','d','a','t',255,0,0,0,128,0});
    check(decode_extra(q).pixels==im.pixels&&decode_thumbnail(q,128).bitmap.width==2);
    q.pop_back();rejects(q);
    V c(2048,' ');
    unsigned pos=0;
    for(auto s:{"srcdocid: NONE","rtype: 1","rpelcnt: 000008,000002","rorient: 000,270"}){
        auto v=text(s);std::copy(v.begin(),v.end(),c.begin()+pos);pos+=128;
    }
    c.insert(c.end(),{192,4,0,64});
    check(decode_extra(c).pixels==V(64,255));
    check(decode_thumbnail(c,4).bitmap.width==4);
    c.resize(2048);rejects(c);
}
static void pages(){
    auto pdf=text(R"(%PDF-1.5
1 0 obj <</Type/Catalog/Pages 2 0 R>>endobj
2 0 obj <</Type/Pages/Kids[3 0 R]/MediaBox[0 0 100 100]/CropBox[20 10 80 60]>>endobj
3 0 obj <</Type/Page/MediaBox[90 90 0 0]/Rotate 5 0 R/UserUnit 2/Contents 4 0 R>>endobj
4 0 obj <<>>stream
1 0 0 rg 20 10 60 50 re f
endstream
endobj
5 0 obj 90 endobj
%%EOF)");
    auto s=parse_scene(pdf);
    check(s.info.width==200&&s.info.height==240);
    auto large=text(R"(%PDF-1.4
1 0 obj <</Type/Catalog/Pages 2 0 R>>endobj
2 0 obj <</Type/Pages/Kids[3 0 R]/MediaBox[0 0 60000 30000]>>endobj
3 0 obj <</Type/Page/Contents 4 0 R>>endobj
4 0 obj <<>>stream
0 0 1 rg 0 0 60000 30000 re f
endstream
endobj
%%EOF)");
    auto l=parse_scene(large);
    std::shared_ptr<SvgPage> commands;
    check(l.info.width==4096&&l.prepare(0,128,&commands).width==128&&commands);
    SvgViewport view{32000,16000,5100,2600,16,16};
    auto tile=commands->draw(0,&view);
    check(tile.width==16&&tile.pixels[0]==255&&tile.pixels[2]==0);
}
static void medical(){
    for(auto sigmoid:{false,true}){
        V d(128);d.insert(d.end(),{'D','I','C','M'});
        auto element=[&](unsigned g,unsigned t,V bytes){
            auto at=unsigned(d.size());d.resize(at+8);
            put(d,at,g|(t<<16));put(d,at+4,unsigned(bytes.size()));
            d.insert(d.end(),bytes.begin(),bytes.end());
        };
        element(40,4,text("MONOCHROME2 "));element(40,16,{1,0});element(40,17,{4,0});
        element(40,256,{8,0});element(40,257,{8,0});
        element(40,0x1050,text("10"));element(40,0x1051,text("10"));
        element(40,0x1056,text(sigmoid?"SIGMOID ":"LINEAR_EXACT"));
        element(0x7fe0,16,{5,10,15,20});
        auto im=decode_extra(d);
        check(im.pixels[0]==(sigmoid?30:0)&&im.pixels[4]==128&&im.pixels[8]==(sigmoid?225:255));
    }
}
static void texture(){
    V b(148);
    put(b,0,0x20534444);put(b,4,124);put(b,12,1);put(b,16,1);put(b,28,1);
    put(b,76,32);put(b,80,4);put(b,84,0x30315844);put(b,128,35);put(b,132,3);put(b,140,1);
    b.insert(b.end(),{255,255,0,0});
    check(decode_extra(b).pixels==V({0,0,255,255}));
    put(b,128,34);put(b,148,0x3c000000);
    check(decode_extra(b).pixels==V({0,255,0,255}));
    b.pop_back();rejects(b);
}
static void views(){
    V b{137,80,78,71,13,10,26,10};
    auto chunk=[&](std::string_view key,V data){
        auto at=unsigned(b.size());
        b.resize(at+4);put(b,at,unsigned(data.size()),true);
        b.insert(b.end(),key.begin(),key.end());
        b.insert(b.end(),data.begin(),data.end());
        auto crc=scene::crc(SceneBytes(b).subspan(at+4));
        at=unsigned(b.size());b.resize(at+4);put(b,at,crc,true);
    };
    chunk("IHDR",{0,0,0,2,0,0,0,1,8,2,0,0,0});
    chunk("IDAT",deflate::encode_zlib(V{0,255,0,0,0,0,255}));
    chunk("IEND",{});
    Image original{2,1,{0,0,255,255,255,0,0,255}};
    std::string_view kind;
    check(!ScenePlayback::photo_views(b,original,".png",kind));
    auto player=ScenePlayback::photo_views(b,original,".PNS",kind);
    check(player&&player->pages()==3&&player->page(0).pixels==original.pixels);
    check(player->page(1).pixels==V({0,0,255,255}));
    check(player->page(2).pixels==V({255,0,0,255}));
    b={255,216,255,226,0,60,'M','P','F',0,'I','I',42,0,8,0,0,0,1,0,2,176,7,0};
    b.resize(80);put(b,24,32);put(b,28,22);put(b,52,4);put(b,56,54);
    b[64]=255;b[65]=216;b[66]=255;b[67]=217;
    auto mpo=ScenePlayback::photo_views(b,original,".mpo",kind);check(mpo&&mpo->pages()==2);
    V x={255,216,255,225,0,0};
    auto tags=text("http://ns.adobe.com/xap/1.0/ GPano:ProjectionType=\"equirectangular\"");
    put(x,4,unsigned(tags.size())+2,true,2);
    x.insert(x.end(),tags.begin(),tags.end());
    check(ScenePlayback::photo_views(x,original,".jpg",kind)&&kind=="360 panorama");
}

int main()try{
    std::cout<<"Historical pictures\n";stills();
    std::cout<<"Page geometry and zoom\n";pages();
    std::cout<<"DICOM VOI\n";medical();
    std::cout<<"Two-channel textures\n";texture();
    views();
    std::cout<<"Stage 24 PASS\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
