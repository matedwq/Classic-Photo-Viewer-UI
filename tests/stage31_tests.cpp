#include "artwork_test_zip.hpp"
#include "scene.hpp"
#include "thumbnail_decode.hpp"
#include "thumbnail_rows.hpp"
#include "tiff_lzw.hpp"
#include "tiff_fax.hpp"
#include "viewport.hpp"
#include <iostream>
#include <stdexcept>

namespace {
using namespace cpv;
void check(bool ok,const char* message){
    if(!ok)throw std::runtime_error(message);
}
unsigned channel(const Image& im,unsigned x,unsigned y,unsigned c=0){
    return im.pixels.at((y*im.width+x)*4+c);
}
void tile(SvgPage& page){
    SvgViewport r{320,160,59,24,182,111};
    SvgViewport all{320,160,0,0,320,160};
    auto reference=page.draw(0,&all);
    auto part=viewport::vector_region(page,r,{});
    for(unsigned y=0;y<r.height;++y)
        check(std::equal(part.pixels.begin()+4*r.width*y,part.pixels.begin()+4*r.width*(y+1),
            reference.pixels.begin()+4*((r.y+y)*320+r.x)),"viewport pixels");
    std::stop_source stop;
    stop.request_stop();
    try{viewport::vector_region(page,r,stop.get_token());}
    catch(const std::runtime_error&){return;}
    throw std::runtime_error("cancelled tile");
}
void book(){
    auto pdf=bytes(R"(%PDF-1.6
1 0 obj <</Type/Catalog/Pages 2 0 R>>endobj
2 0 obj <</Type/Pages/Kids[3 0 R]>>endobj
3 0 obj <</Type/Page/MediaBox[0 0 20 20]>>endobj
4 0 obj <</Type/Catalog/Pages 5 0 R>>endobj
5 0 obj <</Type/Pages/Kids[6 0 R 5 0 R 3 0 R 6 0 R]/MediaBox[0 0 100 50]>>endobj
6 0 obj <</Type/Page/Resources<</ExtGState<</G<</ca 0.5>>>>/XObject<</Paint 8 0 R>>>>/Contents 7 0 R>>endobj
7 0 obj <<>>stream
0 0 75 50 re W n /G gs /Paint Do
endstream
endobj
8 0 obj <</Subtype/Form/BBox[5 0 90 50]/Group<</S/Transparency/I true>>>>stream
1 0 0 rg 0 0 65 50 re f 40 0 60 50 re f
endstream
endobj
trailer <</Root 4 0 R>>
%%EOF)");
    ScenePlayback play{SceneBytes(pdf)};
    check(play.pages()==3 && play.page(1).width==40,"active catalog, cycle and repeated page");
    const auto& m=play.image();
    check(m.width==200 && channel(m,2,50)==255 && channel(m,160,50)==255 && channel(m,195,50)==255,"nested form bounds");
    check(channel(m,30,50)>=127 && channel(m,30,50)<=128 &&
          channel(m,100,50)==channel(m,30,50),"group opacity");
    check(play.page(2).pixels==m.pixels,"repeat traversal");
    auto page=play.take_page();
    check(bool(page),"retained PDF");
    tile(*page);
    for(unsigned edge:{96,128,256,512,1024})
        check(decode_thumbnail(pdf,edge).bitmap.width==std::min(edge,200u),"thumbnail sizing");
}
void xps(){
    auto doc=zip({{"[Content_Types].xml",bytes("<Types/>")},
        {"seq.fdseq",bytes("<FixedDocumentSequence><DocumentReference Source=\"d/book.fdoc\"/></FixedDocumentSequence>")},
        {"d/book.fdoc",bytes("<FixedDocument><PageContent Source=\"b.fpage\"/><PageContent Source=\"a.fpage\"/></FixedDocument>")},
        {"d/a.fpage",bytes("<FixedPage Width=\"30\" Height=\"20\"></FixedPage>")},
        {"d/b.fpage",bytes(R"(<FixedPage Width="160" Height="80">
<FixedPage.Resources><ResourceDictionary>
<PathGeometry x:Key="Box" Figures="M 0,0 H 160 V 80 H 0 Z"/>
<LinearGradientBrush x:Key="Ink" StartPoint="0,0" EndPoint="1,0">
<GradientStop Offset="0" Color="sc#1,1,0,0"/><GradientStop Offset="1" Color="sc#1,0,0,1"/>
</LinearGradientBrush>
</ResourceDictionary></FixedPage.Resources>
<Path Data="{StaticResource Box}" Fill="{StaticResource Ink}"/>
<Path Clip="F 0 M 0,0 H160 V80 H0 Z" Data="F 1 M 40,20 H120 V60 H40 Z" Fill="sc#1,0.5,0,0"/>
</FixedPage>)")}});
    ScenePlayback play{SceneBytes(doc)};
    auto& image=play.image();
    check(play.pages()==2 && image.width==160 && play.page(1).width==30,"XPS page order");
    check(channel(image,10,10,2)>220 && channel(image,150,10)>220,"XPS gradient");
    check(channel(image,80,40,2)==188 && channel(image,80,40)==0,"linear scRGB");
    tile(*play.take_page());
    check(decode_thumbnail(doc,96).bitmap.width==96,"XPS thumbnail");
    // Inline image handling consumes the whole path. The rest of the page
    // can extend beyond the scanner's 64 KiB lookahead.
    auto longPage=zip({{"[Content_Types].xml",bytes("<Types/>")},
        {"p.fpage",bytes(std::string(R"(<FixedPage Width="40" Height="30">
<Path Data="M0 0H5V5H0Z"><Path.Fill><ImageBrush ImageSource="missing.png"/></Path.Fill></Path>)")+
            std::string(68000,' ')+R"(<Path Data="M0 0H40V30H0Z" Fill="#FF0000"/></FixedPage>)")}});
    auto last=parse_scene(longPage).draw(0,0);
    check(channel(last,20,10,2)==255 && channel(last,20,10)==0,"long XPS page tail");
}
Bytes packed(std::string bits){
    Bytes b((bits.size()+7)/8);
    for(unsigned i=0;i<bits.size();++i)if(bits[i]=='1')b[i/8]|=128>>(i%8);
    return b;
}
void scans(){
    Bytes container=bytes("DJVU");
    auto chunk=[&](std::string tag,Bytes payload){
        add(container,bytes(tag));be(container,unsigned(payload.size()));
        add(container,payload);
        if(payload.size()%2)container.push_back(0);
    };
    chunk("INFO",{0,8,0,2,24,0,44,1,22,1});
    auto fax=bytes("MMR");
    add(fax,{0,0,8,0,2});
    add(fax,packed("11")); // two all-white rows using vertical zero
    chunk("Smmr",fax);
    auto dj=bytes("AT&TFORM");be(dj,unsigned(container.size()));add(dj,container);
    ScenePlayback play{SceneBytes(dj)};
    check(play.image().pixels==Bytes(64,255),"DjVu MMR");
    check(decode_thumbnail(dj,4).bitmap.pixels==Bytes(16,255),"packed MMR thumbnail");
}
void glyphTile(){
    SvgPage page;
    page.assets.document=true;
    page.originalWidth=320;page.originalHeight=160;
    page.markup=R"(<svg width="320" height="160" viewBox="0 0 320 160">)";
    page.assets.outlines.push_back({"M0 0H10V10H0Z",11});
    for(unsigned x:{1,55,140,239,300}){
        auto begin=page.markup.size();
        page.markup+="<path data-outline=\"0\" fill=\"red\" transform=\"translate("+std::to_string(x)+" 40)\"/>";
        page.text.push_back({begin,page.markup.size(),x-11.,29.,x+11.,51.});
    }
    page.markup+="</svg>";
    tile(page);
}
void codes(){
    const std::string white="10011",black="00110101000101",eol="000000000001";
    check(decode_pdf_t4(packed(white+black),8,2,false,false,false)==Bytes({0,255}),"T4 plain");
    check(decode_pdf_t4(packed(eol+"1"+white+eol+"01"),8,2,true,true,false)==Bytes({0,0}),"T4 mixed");
    check(decode_pdf_t4(packed(white+"000"+black),8,2,false,false,true)==Bytes({0,255}),"T4 aligned");
    for(unsigned early:{0u,1u}){
        std::string bits;
        auto push=[&](unsigned n,unsigned k){while(k)bits+=char('0'+((n>>--k)&1));};
        push(256,9);
        Bytes raw;
        for(unsigned i=0;i<600;++i){
            raw.push_back(std::uint8_t(i));
            push(raw.back(),i>=255-early?10:9);
        }
        push(257,10);
        check(decode_pdf_lzw(packed(bits),raw.size(),early!=0)==raw,"LZW width transition");
        bool rejected=false;
        try{decode_pdf_lzw(packed(bits),raw.size()-1,early!=0);}
        catch(const std::runtime_error&){rejected=true;}
        check(rejected,"LZW output limit");
    }
}
template<unsigned step,bool alpha>
void reduce(){
    constexpr unsigned w=2003,h=1077,stride=step*w+7;
    Bytes data(stride*h);
    unsigned state=239;
    for(auto& x:data){state=state*1664525+1013904223;x=std::uint8_t(state>>24);}
    for(unsigned edge:{10,96,128,256,500,512,1024}){
        auto bitmap=[&](bool scalar){
            ScopedDecodePolicy policy({scalar,scalar});
            ThumbnailRows rows(w,h,edge,{},{},true);
            for(unsigned i=0;i<h;i+=337){
                auto count=std::min(337u,h-i);
                rows.batch<step,alpha>(std::span(data).subspan(std::size_t(i)*stride),stride,count);
            }
            return rows.finish();
        };
        auto a=bitmap(true),b=bitmap(false);
        check(a.has_alpha==b.has_alpha&&a.pixels==b.pixels,"row reduction differs");
    }
}
}
int main()try{
    book();xps();codes();scans();glyphTile();
    reduce<3,false>();reduce<4,false>();reduce<4,true>();
    std::cout<<"Stage 31 PASS\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
