#include "artwork_test_zip.hpp"
#include "cyrillic.hpp"
#include "decode_policy.hpp"
#include "image_decode.hpp"
#include "scene.hpp"
#include "thumbnail_decode.hpp"
#include "viewport.hpp"
#include <iostream>
#include <stdexcept>
namespace {
using namespace cpv;
void check(bool ok,const char* message){
    if(!ok)throw std::runtime_error(message);
}
unsigned at(const Image& im,unsigned x,unsigned y,unsigned k=0){
    return im.pixels.at(4ull*(y*im.width+x)+k);
}
void kodak(bool high){
    const unsigned stride=high?512:256,w=high?493:320,h=high?373:240;
    Bytes b(512+244*stride);
    b[0]=b[1]='I';le(b,2,42,2);le(b,4,8);
    auto str=[&](unsigned pos, std::string_view s){
        std::copy(s.begin(),s.end(),b.begin()+pos);return unsigned(s.size()+1);
    };
    auto entry=[&](unsigned i,unsigned key,unsigned value,unsigned type=4,unsigned count=1){
        le(b,i,key,2);le(b,i+2,type,2);le(b,i+4,count);le(b,i+8,value);
    };
    le(b,8,3,2);
    entry(10,271,256,2,str(256,"Eastman Kodak Company"));
    entry(22,272,300,2,str(300,"KODAK DC25 DIGITAL CAMERA"));
    entry(34,330,64);
    le(b,64,9,2);
    entry(66,256,w);entry(78,257,h);entry(90,258,8);entry(102,259,1);
    entry(114,262,32803);entry(126,273,512);entry(138,277,1);entry(150,278,h);entry(162,279,244*stride);
    for(size_t i=512;i<b.size();++i)b[i]=uint8_t((i*3691u)^(i>>3)^(i/stride));
    b[512]=1;b[513]=37;b[516]=uint8_t(!high);
    auto im=decode_image(b);
    check(im.width==w&&im.height==h,"DC25 active geometry");
    auto thumb=decode_thumbnail(b,256).bitmap;
    ScopedDecodePolicy policy({true,true});
    check(im.pixels==decode_image(b).pixels&&thumb.pixels==decode_thumbnail(b,256).bitmap.pixels,
          "DC25 scalar equivalence");
}
void pdf(){
    auto b=bytes(R"(%PDF-1.5
1 0 obj <</Type/Catalog/Pages 2 0 R>>endobj
2 0 obj <</Type/Pages/Kids[3 0 R 9 0 R 7 0 R 11 0 R 13 0 R]/Count 5/MediaBox[0 0 96 96]>>endobj
3 0 obj <</Type/Page/Contents 4 0 R/Resources<</Font<</F 5 0 R>>/ExtGState<</A <</ca 6 0 R>>>>>> >>endobj
4 0 obj <<>>stream
/A gs 0 0 0 rg 0 0 96 32 re f BT /F 10 Tf 3 65 Td <C0A8B8FFC1> Tj ET
endstream
endobj
5 0 obj <</Type/Font/Subtype/TrueType/BaseFont/CPV/Encoding<</BaseEncoding/CP1251/Differences [193 /Zhecyrillic]>>>>endobj
6 0 obj 0.5 endobj
7 0 obj <</Type/Page/Contents 8 0 R>>endobj
8 0 obj <<>>stream
1 0 0 rg 0 0 96 96 re f
endstream
endobj
9 0 obj <</Type/Page/Contents 10 0 R>>endobj
10 0 obj <<>>stream
q 1 0 0 -1 0 96.0 cm q 1 0 0 1 +3 .25 cm Q Q
endstream
endobj
11 0 obj <</Type/Page/Contents 12 0 R>>endobj
12 0 obj <<>>stream
q /Missing Do Q
endstream
endobj
13 0 obj <</Type/Page/Contents 14 0 R>>endobj
14 0 obj <<>>stream
q 1 0 0 1 0 cm Q
endstream
endobj
%%EOF)");
    auto s=parse_scene(b);
    std::shared_ptr<SvgPage> p;
    auto im=s.prepare(0,0,&p);
    check(s.pages==5&&p&&p->markup.find("\xd0\x90\xd0\x81\xd1\x91\xd1\x8f\xd0\x96")!=std::string::npos,
          "Cyrillic base and Differences precedence");
    check(at(im,32,im.height-8)>=125&&at(im,32,im.height-8)<=130,"Indirect PDF opacity");
    auto blank=s.draw(1,0);
    check(blank.width==im.width&&blank.height==im.height&&
          std::all_of(blank.pixels.begin(),blank.pixels.end(),[](auto c){return c==255;}),
          "Blank verso with transforms");
    for(auto index:{3u,4u}){
        bool rejected=false;
        try{(void)s.draw(index,0);}catch(const std::runtime_error&){rejected=true;}
        check(rejected,"Invalid commands cannot substitute a blank page");
    }
    auto red=s.draw(2,0);
    check(at(red,32,32)==0&&at(red,32,32,2)==255&&s.draw(0,0).pixels==im.pixels,"Adjacent pages");
    auto full=viewport::vector_region(*p,{387,387,0,0,387,387},{});
    auto part=viewport::vector_region(*p,{387,387,7,94,73,255},{});
    for(unsigned y=0;y<part.height;++y){
        auto row=part.pixels.data()+4*y*part.width;
        check(std::equal(row,row+4*part.width,full.pixels.data()+4*((94+y)*full.width+7)),"PDF viewport seam");
    }
}
void print(){
    for(auto header:{"%!PS-Adobe-3.0","%!PS-Adobe-3.0 EPSF-3.0"}){
        auto data=bytes(std::string(header)+R"(
%%BoundingBox: 0 0 96 96
0 setgray 4 setlinewidth [12 8 4 8] 0 setdash
0 48 moveto 96 48 lineto stroke
/CPV-CP1251 12 selectfont 4 70 moveto <DF> show
showpage
%%EOF
)");
        auto scene=parse_scene(data);
        std::shared_ptr<SvgPage> page;
        auto im=scene.prepare(0,0,&page);
        auto ink=[&](unsigned u){return at(im,u*im.width/96,im.height/2)<120;};
        check(ink(5)&&!ink(16)&&ink(22)&&!ink(29)&&ink(39),"PostScript multi-part dash");
        check(page&&page->markup.find("\xd0\xaf")!=std::string::npos,"Cyrillic selectfont");
    }
}
void xps(){
    auto b=zip({{"[Content_Types].xml",bytes("<Types/>")},
        {"s.fdseq",bytes("<FixedDocumentSequence><DocumentReference Source='b.fdoc'/></FixedDocumentSequence>")},
        {"b.fdoc",bytes("<FixedDocument><PageContent Source='p.fpage'/></FixedDocument>")},
        {"p.fpage",bytes(R"(<FixedPage Width="128" Height="128">
<FixedPage.Resources><ResourceDictionary Source="res/a.xml"/></FixedPage.Resources>
<Canvas OpacityMask="{StaticResource Veil}">
<Path Fill="{StaticResource Ink}" Data="M0,0 H128 V64 H0 Z"/></Canvas>
<Path Fill="{StaticResource Ink}" Data="M0,64 H128 V128 H0 Z"/>
</FixedPage>)")},
        {"res/a.xml",bytes("<ResourceDictionary><ResourceDictionary Source='b.xml'/></ResourceDictionary>")},
        {"res/b.xml",bytes(R"(<ResourceDictionary><ResourceDictionary Source="a.xml"/>
<SolidColorBrush x:Key="Ink" Color="#FFFF0000"/>
<SolidColorBrush x:Key="Veil" Color="#80000000" Opacity="0.5"/></ResourceDictionary>)")}});
    auto im=decode_image(b);
    check(at(im,30,20,2)==255&&at(im,30,20)>=189&&at(im,30,20)<=193&&at(im,30,98)==0,
          "Nested XPS dictionaries and alpha");
}
void dashed(){
    auto data=bytes(R"(<svg width="96" height="16" xmlns="http://www.w3.org/2000/svg">
<path d="M0 8 H96" fill="none" stroke="red" stroke-width="4" stroke-dasharray="10 4 2 4"/>
</svg>)");
    auto im=decode_image(data);
    for(unsigned x=0;x<96;++x){
        unsigned pos=x%20;
        check(at(im,x,8,3)==(pos<10||(pos>=14&&pos<16)?255:0),"Four-part SVG dash");
    }
    // Dense, disjoint pen strokes. No row intersects every dash.
    std::string lines="<svg width='900' height='600'>";
    for(unsigned i=0;i<120;++i)
        lines+="<path d='M"+std::to_string(i*2)+" 0 l600 600' stroke='black' "
               "stroke-width='1' stroke-dasharray='1 2' fill='none'/>";
    auto dense=bytes(lines+"</svg>");
    check(decode_image(dense).width==900&&decode_thumbnail(dense,512).bitmap.width==512,
          "Sparse edge budget for diagonal pen strokes");
}
void cad(){
    auto dxf=bytes("0\nSECTION\n2\nENTITIES\n0\nHATCH\n91\n1\n92\n2\n93\n4\n10\n0\n20\n0\n"
        "10\n100\n20\n0\n10\n100\n20\n100\n10\n0\n20\n100\n97\n0\n75\n0\n70\n0\n78\n1\n"
        "53\n0\n43\n0\n44\n0\n45\n5\n46\n10\n79\n2\n49\n10\n49\n-10\n0\nENDSEC\n0\nEOF\n");
    auto t=decode_thumbnail(dxf,256).bitmap;
    unsigned lines=0;
    for(unsigned y=11;y<245;++y){
        unsigned hits=0;
        for(unsigned x=11;x<245;++x)hits+=t.pixels.at((256*y+x)*4)<192;
        if(hits>90&&hits<145)++lines;
    }
    check(lines>=9&&lines<=18,"DXF dash and gap");
    Bytes w(18);le(w,0,0x90001);le(w,4,0x300,2);
    auto wm=[&](unsigned op,Bytes p){word(w,3+unsigned(p.size()/2));word(w,op,2);add(w,p);};
    wm(0x20c,{64,0,64,0});wm(0x2fc,{0,0,255,0,0,0,0,0});wm(0x12d,{0,0});
    Bytes polygons;
    for(unsigned p:{2,4,4,2,2,62,2,62,62,2,62,20,20,44,20,44,44,20,44})word(polygons,p,2);
    wm(0x538,polygons);wm(0,{});le(w,6,unsigned(w.size()/2));
    auto im=decode_image(w);
    check(at(im,10,10)<10&&at(im,10,10,2)>240&&(at(im,32,32)>240||!at(im,32,32,3)),"WMF hole");
    Bytes e(88);le(e,0,1);le(e,4,88);le(e,16,63);le(e,20,63);le(e,40,0x464d4520);
    Bytes tri(96);le(tri,0,118);le(tri,4,96);le(tri,24,3);le(tri,28,1);le(tri,32,2);
    le(tri,44,0xff00,2);le(tri,52,64);le(tri,62,0xff00,2);le(tri,72,64);le(tri,80,0xff00,2);
    le(tri,88,1);le(tri,92,2);add(e,tri);
    for(unsigned p:{14,20,0,0,20})word(e,p);
    le(e,48,unsigned(e.size()));
    im=decode_image(e);
    check(at(im,4,4,2)>210&&at(im,55,4,1)>210&&at(im,4,55)>210,"EMF mesh vertices");
    for(unsigned c=0;c<3;++c)check(at(im,21,21,c)>76&&at(im,21,21,c)<94,"EMF mesh centre");
}
}
int main()try{
    kodak(true);kodak(false);pdf();print();xps();cad();dashed();
    std::cout<<"Stage 63 document and sensor tests passed\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
