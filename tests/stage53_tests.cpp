#include "artwork_test_zip.hpp"
#include "scene.hpp"
#include "image_decode.hpp"
#include "thumbnail_decode.hpp"
#include "viewport.hpp"
#include <iostream>
#include <stdexcept>

namespace {
using namespace cpv;
void check(bool ok,const char* reason){
    if(!ok)throw std::runtime_error(reason);
}
unsigned channel(const Image& im,unsigned x,unsigned y,unsigned c=0){
    return im.pixels.at(4*(size_t(y)*im.width+x)+c);
}
void document(const Bytes& data){
    auto scene=parse_scene(data);
    std::shared_ptr<SvgPage> page;
    auto im=scene.prepare(0,0,&page);
    check(bool(page)&&im.width>=64&&im.height>=64,"Missing page");
    auto mid=im.height/2;
    auto at=[&](unsigned p){return channel(im,p*im.width/64,mid);};
    check(at(3)==255&&at(19)>=125&&at(19)<145&&at(30)>165&&at(30)<195&&at(59)==255,
          "Bounded gradient and opacity");
    auto full=viewport::vector_region(*page,{511,472,0,0,511,472},{});
    auto tile=viewport::vector_region(*page,{511,472,117,90,95,165},{});
    for(unsigned y=0;y<tile.height;++y)
        check(std::equal(tile.pixels.begin()+y*380,tile.pixels.begin()+(y+1)*380,
                         full.pixels.begin()+4*((90+y)*511+117)),"Detail seam");
    for(auto n:{96,128,256,512,1024})check(decode_thumbnail(data,n).bitmap.width>0,"Print thumbnail");
}
void print(){
    std::string shading=R"(<</ShadingType 2/Coords[16 0 48 0]/ColorSpace/DeviceGray
/Function<</FunctionType 2/Domain[0 1]/N 1>>>>)";
    document(bytes(R"(%PDF-1.6
1 0 obj <</Type/Catalog/Pages 2 0 R>>endobj
2 0 obj <</Type/Pages/Kids[3 0 R]/MediaBox[0 0 64 64]>>endobj
3 0 obj <</Type/Page/Contents 4 0 R/Resources<</Shading<</S 5 0 R>>/ExtGState<</A <</ca 0.5>>>>>> >>endobj
4 0 obj <<>>stream
/A gs /S sh
endstream
endobj
5 0 obj )"+shading+" endobj\n%%EOF"));
    for(auto magic:{"%!PS-Adobe-3.0","%!PS-Adobe-3.0 EPSF-3.0"}){
        document(bytes(std::string(magic)+"\n%%BoundingBox: 0 0 64 64\n0.5 .setfillconstantalpha\n"
                       +shading+" shfill\nshowpage\n%%EOF\n"));
    }
}
void xps(){
    auto fixture=zip({{"[Content_Types].xml",bytes("<Types/>")},
        {"seq.fdseq",bytes("<FixedDocumentSequence><DocumentReference Source=\"book.fdoc\"/></FixedDocumentSequence>")},
        {"book.fdoc",bytes("<FixedDocument><PageContent Source=\"a.fpage\"/></FixedDocument>")},
        {"a.fpage",bytes(R"(<FixedPage Width="160" Height="80">
<FixedPage.Resources><ResourceDictionary><SolidColorBrush x:Key="Ink" Color="#FF000000" Opacity="0.5"/>
</ResourceDictionary></FixedPage.Resources>
<Path Data="M 0,0 H160 V40 H0Z"><Path.Fill>
<LinearGradientBrush StartPoint="0,0" EndPoint="1,0" Opacity="0.5">
<GradientStop Offset="0" Color="#FFFF0000"/><GradientStop Offset="1" Color="#FF0000FF"/>
</LinearGradientBrush></Path.Fill></Path>
<Path Data="M 0,40 H160 V80 H0Z" Fill="{StaticResource Ink}" />
<Path Data="M 0,60 H160" StrokeThickness="10"><Path.Stroke>
<SolidColorBrush Color="#FF00FF00" Opacity="0.5"/></Path.Stroke></Path>
</FixedPage>)")}});
    auto im=decode_image(fixture);
    check(channel(im,10,15,2)>230&&channel(im,150,15)>230&&channel(im,10,15,1)>120&&
          channel(im,10,15,1)<135,"Inline XPS gradient");
    check(channel(im,10,50)>120&&channel(im,10,50)<135&&channel(im,80,60,1)>180&&
          channel(im,80,60)<75,"XPS brush opacity");
}
void cad(){
    auto shape=[](std::string style){
        return bytes("0\nSECTION\n2\nENTITIES\n0\nHATCH\n91\n1\n92\n2\n93\n4\n10\n0\n20\n0\n"
          "10\n100\n20\n0\n10\n100\n20\n100\n10\n0\n20\n100\n97\n0\n75\n0\n"+style+"0\nENDSEC\n0\nEOF\n");
    };
    auto stripes=shape("70\n0\n78\n1\n53\n0\n43\n0\n44\n0\n45\n0\n46\n10\n79\n0\n");
    auto ramp=shape("70\n1\n450\n1\n460\n0\n421\n16711680\n421\n255\n470\nLINEAR\n");
    for(unsigned edge:{96,128,256,512,1024}){
        auto t=decode_thumbnail(stripes,edge).bitmap;
        unsigned stripesSeen=0;
        bool dark=false;
        for(unsigned j=edge/16;j<edge-edge/16;++j){
            bool hit=t.pixels.at(4*(j*edge+edge/2))<140;
            if(hit&&!dark)++stripesSeen;
            dark=hit;
        }
        check(stripesSeen==9,"DXF stripe spacing");
        auto r=decode_thumbnail(ramp,edge).bitmap;
        check(r.pixels.at(4*(edge*edge/2+edge/8)+2)>190&&r.pixels.at(4*(edge*edge/2+7*edge/8))>190,
              "DXF true-colour ramp");
    }
}
void metafile(){
    Bytes w(18);le(w,0,0x90001);le(w,4,0x300,2);
    auto wm=[&](unsigned op,Bytes p){
        word(w,3+unsigned(p.size()/2));word(w,op,2);add(w,p);
    };
    wm(0x20c,{64,0,64,0});wm(0x201,{0,255,0,0});
    wm(0x2fc,{2,0,255,0,0,0,4,0});wm(0x12d,{0,0});
    wm(0x41b,{64,0,64,0,0,0,0,0});wm(0,{});le(w,6,unsigned(w.size()/2));
    Image im=decode_image(w);
    unsigned green=0,red=0;
    for(size_t i=0;i<im.pixels.size();i+=4){
        green+=im.pixels[i+1]>200;
        red+=im.pixels[i+2]>75;
    }
    check(green>500&&red>300,"WMF cross hatch");
    Bytes e(88);le(e,0,1);le(e,4,88);le(e,16,63);le(e,20,63);le(e,40,0x464d4520);
    Bytes record(76);
    le(record,0,118);le(record,4,76);le(record,24,2);le(record,28,1);
    le(record,44,0xff00,2);le(record,52,64);le(record,56,64);le(record,64,0xff00,2);le(record,72,1);
    add(e,record);
    for(unsigned k:{14,20,0,0,20})word(e,k);
    le(e,48,unsigned(e.size()));
    im=decode_image(e);
    check(channel(im,5,32,2)>210&&channel(im,58,32)>210,"EMF rectangle gradient");
}
}
int main()try{
    print();xps();cad();metafile();
    std::cout<<"Stage 53 native document checks passed\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
