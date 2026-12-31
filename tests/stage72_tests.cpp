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
void codes(){
    check(cyrillic_byte(Cyrillic::dos,0xf0)==0x401&&cyrillic_byte(Cyrillic::koi8u,0xb6)==0x406&&
          cyrillic_byte(Cyrillic::mac,0xdf)==0x44f&&cyrillic_encoding("CP8660")==Cyrillic::none,"Cyrillic tables");
    for(auto header:{"%!PS-Adobe-3.0","%!PS-Adobe-3.0 EPSF-3.0"}){
        auto b=bytes(std::string(header)+R"(
%%BoundingBox: 0 0 96 96
/CPV-KOI8-R 12 selectfont 3 60 moveto <F0D2C9D7C5D4> show
showpage
%%EOF
)");
        std::shared_ptr<SvgPage> p;
        parse_scene(b).prepare(0,0,&p);
        check(p&&p->markup.find("\xd0\x9f\xd1\x80\xd0\xb8\xd0\xb2\xd0\xb5\xd1\x82")!=std::string::npos,"KOI8-R print");
    }
}
#include "stage78_pdf.inc"
void pdf(){
    auto b=bytes(R"(%PDF-1.5
1 0 obj <</Type/Catalog/Pages 2 0 R>>endobj
2 0 obj <</Type/Pages/Kids[3 0 R]/Count 1/MediaBox[0 0 96 96]>>endobj
3 0 obj <</Type/Page/Contents 4 0 R/Resources<</Font<</F 5 0 R>>/XObject<</I 8 0 R>>/ExtGState<</A <</SMask 6 0 R>>/Off <</SMask/None>>>>>> >>endobj
4 0 obj <<>>stream
/A gs 0 g 0 0 96 96 re f /Off gs
BT /F 12 Tf 2 86 Td <80F0F1EF> Tj ET
q 12 0 0 12 2 3 cm /I Do Q q 12 0 0 12 67 3 cm /I Do Q
0 0 1 rg 73 50 m 82 60 92 48 92 31 c 73 31 l h f
endstream
endobj
5 0 obj <</Type/Font/Subtype/TrueType/BaseFont/CPV/Encoding/CP866>>endobj
6 0 obj <</S/Luminosity/G 7 0 R>>endobj
7 0 obj <</Type/XObject/Subtype/Form/BBox[0 0 48 96]/Group<</S/Transparency/CS/DeviceGray>>>>stream
0.5 g 0 0 96 96 re f
endstream
endobj
8 0 obj <</Type/XObject/Subtype/Image/ColorSpace/DeviceRGB/Width 1/Height 1/BitsPerComponent 8/Length 3>>stream
abc
endstream
endobj
%%EOF)");
    std::shared_ptr<SvgPage> p;
    auto im=parse_scene(b).prepare(0,0,&p);
    check(p&&p->markup.find("\xd0\x90\xd0\x81\xd1\x91\xd1\x8f")!=std::string::npos,"DOS PDF text");
    check(at(im,im.width/4,im.height/2)>=125&&at(im,im.width/4,im.height/2)<=130&&at(im,im.width*2/3,im.height/2)==255,"PDF luminosity and bounds");
    check(p->assets.decoded.size()==1&&at(im,im.width/12,im.height*9/10)==99&&
          at(im,im.width*3/4,im.height*9/10)==99,"Shared XObject and reset");
    check(p->text.size()>=5,"Indexed page marks");
    auto full=viewport::vector_region(*p,{571,571,0,0,571,571},{});
    for(unsigned left:{9u,237u,449u}){
        auto part=viewport::vector_region(*p,{571,571,left,105,105,447},{});
        for(unsigned y=0;y<part.height;++y){
            auto r=part.pixels.data()+4*y*part.width;
            check(std::equal(r,r+4*part.width,full.pixels.data()+4*((105+y)*571+left)),"Masked tile seam");
        }
    }
    check(decode_thumbnail(b,64).bitmap.width==64,"Masked thumbnail");
}
void xps(){
    auto b=zip({{"[Content_Types].xml",bytes("<Types/>")},
        {"s.fdseq",bytes("<FixedDocumentSequence><DocumentReference Source='b.fdoc'/></FixedDocumentSequence>")},
        {"b.fdoc",bytes("<FixedDocument><PageContent Source='p.fpage'/></FixedDocument>")},
        {"p.fpage",bytes(R"(<FixedPage Width="128" Height="128">
<FixedPage.Resources><ResourceDictionary>
<MatrixTransform x:Key="Shift" Matrix="1,0,0,1,16,0"/>
<PathGeometry x:Key="Cut" Figures="M0,0 H48 V64 H0 Z"/>
<LinearGradientBrush x:Key="Fade" MappingMode="Absolute" StartPoint="0,0" EndPoint="128,0">
<GradientStop Offset="0" Color="#00FFFFFF"/><GradientStop Offset="1" Color="#FFFFFFFF"/>
</LinearGradientBrush>
</ResourceDictionary></FixedPage.Resources>
<Path Fill="#FFFF0000" Data="M0,0 H128 V64 H0 Z" Clip="{StaticResource Cut}" RenderTransform="{StaticResource Shift}">
<Path.OpacityMask><SolidColorBrush Color="#80000000"/></Path.OpacityMask></Path>
<Path Fill="#FF000000" Data="M0,64 H128 V128 H0 Z" OpacityMask="{StaticResource Fade}"/>
</FixedPage>)")}});
    auto im=decode_image(b);
    check(at(im,3,25)==255&&at(im,35,25)>120&&at(im,35,25)<132&&at(im,81,25)==255,"XPS matrix, clip, mask");
    check(at(im,15,90)>200&&at(im,109,90)<55,"XPS resource mask gradient");
}
void dxf(){
    auto drawing=[](std::string text,unsigned alpha){
        auto data=bytes("0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1018\n9\n$DWGCODEPAGE\n3\nANSI_1251\n"
            "0\nENDSEC\n0\nSECTION\n2\nENTITIES\n0\nLINE\n10\n0\n20\n0\n11\n100\n21\n0\n440\n"+
            std::to_string(0x2000000u+alpha)+"\n0\nTEXT\n10\n3\n20\n12\n40\n10\n1\n"+text+"\n0\nENDSEC\n0\nEOF\n");
        return decode_thumbnail(data,256).bitmap;
    };
    auto a=drawing("\xc0\xc1\xb8",128),b=drawing("\\U+0410\\U+0411\\U+0451",128);
    check(a.pixels==b.pixels&&a.pixels!=drawing("AAA",128).pixels,"DXF legacy and Unicode text");
    auto c=drawing("\xc0\xc1\xb8",255);
    check(a.pixels!=c.pixels&&std::equal(a.pixels.begin(),a.pixels.end(),c.pixels.begin(),
        [](unsigned x,unsigned y){return x>=y;}),"DXF alpha coverage");
}
void cad(){
    Bytes e(88);le(e,0,1);le(e,4,88);le(e,16,63);le(e,20,63);le(e,40,0x464d4520);
    Bytes dib(44);le(dib,0,40);le(dib,4,1);le(dib,8,1);le(dib,12,1,2);le(dib,14,32,2);
    dib[42]=128;dib[43]=128;
    Bytes alpha(108);le(alpha,0,114);le(alpha,4,152);le(alpha,32,32);le(alpha,36,32);
    le(alpha,40,0x01800000);le(alpha,52,0x3f800000);le(alpha,64,0x3f800000);
    le(alpha,84,108);le(alpha,88,40);le(alpha,92,148);le(alpha,96,4);le(alpha,100,1);le(alpha,104,1);
    add(e,alpha);add(e,dib);
    Bytes txt(40);le(txt,0,108);le(txt,4,40);le(txt,8,2);le(txt,12,60);le(txt,16,2);le(txt,20,256);
    le(txt,36,0x04100401);add(e,txt);
    Bytes line(40);le(line,0,92);le(line,4,40);le(line,24,2);le(line,28,0x00200020);le(line,32,0x003f003f);
    line[36]=6;line[37]=2;add(e,line);
    for(unsigned p:{14,20,0,0,20})word(e,p);
    le(e,48,unsigned(e.size()));
    std::shared_ptr<SvgPage> page;
    auto im=parse_scene(e).prepare(0,0,&page);
    check(page&&page->markup.find("\xd0\x81\xd0\x90")!=std::string::npos&&page->markup.find("<path")!=std::string::npos,"SmallTextOut and PolyDraw");
    check(at(im,9,10,2)==255&&at(im,9,10,3)>=63&&at(im,9,10,3)<=65,"EMF associated alpha");
    // Large prints may contain hundreds of independent ETO_CLIPPED runs.
    // A per-run bitmap mask would exhaust the work budget on this page.
    Bytes print(e.begin(),e.begin()+88);le(print,16,1199);le(print,20,1199);
    Bytes clipped(80);le(clipped,0,84);le(clipped,4,80);le(clipped,36,30);le(clipped,40,46);
    le(clipped,44,1);le(clipped,48,76);le(clipped,52,4);le(clipped,64,600);le(clipped,68,800);
    le(clipped,76,65);
    for(unsigned i=0;i<48;++i){le(clipped,36,30+i*14);add(print,clipped);}
    for(unsigned p:{14,20,0,0,20})word(print,p);
    le(print,48,unsigned(print.size()));
    auto large=decode_image(print);
    check(large.width==1200&&large.height==1200,"Repeated EMF text clips");
    for(unsigned y=0;y<70;++y)for(unsigned x=600;x<730;++x)check(!at(large,x,y,3),"EMF clip right edge");
    Bytes w(18);le(w,0,0x90001);le(w,4,0x300,2);
    auto wm=[&](unsigned op,Bytes p){word(w,3+unsigned(p.size()/2));word(w,op,2);add(w,p);};
    wm(0x20c,{64,0,64,0});
    Bytes stretch;
    for(unsigned v:{0x20,0xcc,0,1,1,0,0,24,30,16,24})word(stretch,v,2);
    add(stretch,dib);wm(0xf43,stretch);wm(0x214,{4,0,1,0});wm(0x213,{5,0,62,0});wm(0,{});
    le(w,6,unsigned(w.size()/2));
    im=decode_image(w);
    check(im.width==64&&at(im,32,22,2)==128&&at(im,32,22,3)==255&&at(im,15,22,3)==0,"WMF DIB placement");
}
}
int main()try{
    codes();pdf();pdf78();xps();cad();dxf();
    std::cout<<"Stage 72 document tests passed\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
