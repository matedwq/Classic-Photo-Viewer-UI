#include "artwork_test_zip.hpp"
#include "decode_policy.hpp"
#include "dng.hpp"
#include "cyrillic.hpp"
#include "image_decode.hpp"
#include "layers.hpp"
#include "raw.hpp"
#include "jxl_internal.hpp"
#include "thumbnail_decode.hpp"
#include "viewport.hpp"
#include "scene.hpp"
#include <bit>
#include <iostream>
#include <source_location>
#include <stdexcept>

namespace {
using namespace cpv;
void check(bool ok,std::source_location loc=std::source_location::current()){
    if(!ok)throw std::runtime_error("Stage 83 check at line "+std::to_string(loc.line()));
}
template<class F> void reject(F f){
    try{f();}catch(const std::runtime_error&){return;}
    check(false);
}

void real64(Bytes& b,double v){
    auto n=std::bit_cast<std::uint64_t>(v);
    be(b,unsigned(n>>32));be(b,unsigned(n));
}
Bytes operation(unsigned id,const Bytes& body){
    Bytes ops;
    for(auto k:{1u,id,0x01030000u,0u,unsigned(body.size())})be(ops,k);
    add(ops,body);return ops;
}
Bytes bayer(unsigned tag,const Bytes& ops,bool baked=false){
    constexpr unsigned w=48,h=32,fields=13,offset=14+fields*12;
    Bytes b;
    auto field=[&](unsigned id,unsigned v,unsigned type=4,unsigned n=1){
        word(b,id,2);word(b,type,2);word(b,n);word(b,v);
    };
    word(b,0x2a4949);word(b,8);word(b,fields,2);
    field(256,w);field(257,h);field(258,16,3);field(259,1,3);field(262,32803,3);
    field(273,offset+unsigned(ops.size()));field(277,1,3);field(278,h);field(279,w*h*2);
    field(33421,0x20002,3,2);field(33422,0x02010100,1,4);field(50706,0x401,1,4);
    field(tag,ops.empty()?0u:offset,7,ops.empty()?4u:unsigned(ops.size()));word(b,0);
    check(b.size()==offset);add(b,ops);
    for(unsigned y=0;y<h;++y)for(unsigned x=0;x<w;++x){
        const bool selected=x>=3&&x<41&&y>=4&&y<28&&x%2==1&&y%3==1;
        word(b,selected?(baked?32768:2):1000+37*x+167*y,2);
    }
    return b;
}
// Interleaved and planar floating-point LinearRaw, with or without
// horizontal floating-point differencing. Include multiple channel strides.
Bytes linearRaw(unsigned depth,bool planar,bool predicted){
    constexpr unsigned w=32,h=16,count=14,start=14+12*count;
    unsigned planes=planar?3:1,components=3/planes,n=depth/8;
    Bytes b,extra;
    auto list=[&](unsigned a,unsigned c,unsigned e,unsigned size){
        auto pos=start+unsigned(extra.size());
        for(auto v:{a,c,e})word(extra,v,size);
        return pos;
    };
    auto field=[&](unsigned id,unsigned v,unsigned t=4,unsigned m=1){
        word(b,id,2);word(b,t,2);word(b,m);word(b,v);
    };
    word(b,0x2a4949);word(b,8);word(b,count,2);
    field(256,w);field(257,h);field(258,list(depth,depth,depth,2),3,3);
    field(259,predicted?8:1,3);field(262,34892,3);
    Bytes data;
    unsigned sizes[3]{},offsets[3]{};
    for(unsigned plane=0;plane<planes;++plane){
        Bytes payload;
        const auto stride=w*components;
        for(unsigned y=0;y<h;++y){
            Bytes row(stride*n);
            for(unsigned x=0;x<stride;++x){
                const auto c=plane+x%components;
                unsigned exponent=(depth==16?15u:depth==24?63u:127u)-c-1;
                unsigned bits=(exponent<<(depth==16?10:depth==24?16:23))+(x/components+3*y);
                for(unsigned j=0;j<n;++j)
                    row[predicted?(n-1-j)*stride+x:x*n+j]=std::uint8_t(bits>>(8*j));
            }
            if(predicted)for(unsigned x=unsigned(row.size());x-->components;)
                row[x]=std::uint8_t(row[x]-row[x-components]);
            add(payload,row);
        }
        if(predicted)payload=deflate::encode_zlib(payload);
        offsets[plane]=start+12+(planar?24:0)+unsigned(data.size());
        sizes[plane]=unsigned(payload.size());add(data,payload);
    }
    field(273,planar?list(offsets[0],offsets[1],offsets[2],4):offsets[0],4,planes);
    field(277,3,3);field(278,h);
    field(279,planar?list(sizes[0],sizes[1],sizes[2],4):sizes[0],4,planes);
    field(284,planar?2:1,3);field(317,predicted?3:1,3);field(339,list(3,3,3,2),3,3);
    field(50706,0x401,1,4);field(274,1,3);word(b,0);
    add(b,extra);check(b.size()==offsets[0]);add(b,data);return b;
}
void rawTests(){
    Bytes area;
    for(auto k:{4,3,28,41,0,1,3,2})be(area,k);
    auto expected=bayer(51008,{},true);
    auto table=area;be(table,3);be(table,1);table.push_back(128);table.push_back(0);
    auto poly=area;be(poly,0);real64(poly,32768./65535);
    for(unsigned stage:{51008,51009})for(auto op:{operation(7,table),operation(8,poly)}){
        auto sample=bayer(stage,op);
        check(decode_dng(sample).pixels==decode_dng(expected).pixels);
        check(decode_thumbnail(sample,14).bitmap.pixels==decode_thumbnail(expected,14).bitmap.pixels);
    }
    auto bad=table;bad[27]=0;
    reject([&]{raw::unpack_dng(bayer(51008,operation(7,bad)));});
    Bytes trim;for(auto k:{2,4,30,44})be(trim,k);
    auto crop=decode_dng(bayer(51009,operation(6,trim)));
    check(crop.width==40&&crop.height==28);
    Bytes fish;be(fish,1);
    for(double k:{1.,0.,0.,0.,.5,.5})real64(fish,k);
    auto f=bayer(51022,operation(2,fish));
    check(raw::unpack_dng(f).fisheye&&decode_dng(f).pixels!=decode_dng(bayer(51008,{})).pixels);
    fish.pop_back();
    reject([&]{raw::unpack_dng(bayer(51022,operation(2,fish)));});
    for(unsigned d:{16,24,32}){
        auto base=linearRaw(d,false,false);
        auto s=raw::unpack_dng(base);
        check(s.floating.size()==3*32*16&&s.floating[0]==.5f&&s.floating[1]==.25f&&s.floating[2]==.125f);
        for(bool split:{false,true})for(bool predict:{false,true}){
            auto input=linearRaw(d,split,predict);
            check(raw::unpack_dng(input).floating==s.floating);
            check(decode_dng(input).pixels==decode_dng(base).pixels);
            check(decode_thumbnail(input,12).bitmap.pixels==decode_thumbnail(base,12).bitmap.pixels);
        }
    }
}

std::string displayList(const Bytes& data,unsigned page=0){
    std::shared_ptr<SvgPage> p;
    auto s=parse_scene(data);
    check(s.prepare&&page<s.pages);
    auto im=s.prepare(page,0,&p);
    check(p&&im.width&&im.height);
    return p->markup;
}
void pages(){
    check(cyrillic_encoding("/Helvetica-ISO-8859-5",true)==Cyrillic::iso5);
    check(cyrillic_byte(Cyrillic::iso5,0xb0)==0x410&&cyrillic_byte(Cyrillic::iso5,0xf0)==0x2116);
    auto ps=bytes(R"(%!PS-Adobe-3.0
%%BoundingBox: 0 0 96 96
/finish { showpage } def
/CPV-ISO-8859-5 12 selectfont 4 12 moveto <B0B1F1> show
0 1 1 sethsbcolor newpath 1 1 moveto 8 36 60 8 50 70 rcurveto stroke
showpage % showpage
4 24 moveto (showpage) show
showpage
%%EOF
)");
    check(parse_scene(ps).pages==2);
    check(displayList(ps).find("\xd0\x90\xd0\x91\xd1\x91")!=std::string::npos);
    check(displayList(ps,1).find("showpage")!=std::string::npos);
    auto eps=bytes("%!PS-Adobe-3.0 EPSF-3.0\r%%BoundingBox: 0 0 90 70\r/F {rectfill} bind def\r"
                   "%%Page: a 1\r2 3 40 40 F showpage\r%%Page: b 2\r6 6 18 12 F showpage\r");
    auto print=parse_scene(eps);
    check(print.pages==2&&print.draw(0,72).pixels!=print.draw(1,72).pixels);
    auto pdf=bytes(R"(%PDF-1.5
1 0 obj <</Type/Catalog/Pages 2 0 R>>endobj
2 0 obj <</Type/Pages/Kids[3 0 R]/Count 1/MediaBox[0 0 96 96]>>endobj
3 0 obj <</Type/Page/Contents 4 0 R/Resources<<>>>>endobj
4 0 obj <<>>stream
q 48 0 0 48 0 0 cm BI /W 2 /H 1 /CS /RGB /BPC 8 ID  EI xy EI Q
q 48 0 0 48 48 0 cm BI /W 1 /H 1 /CS /RGB /BPC 8 ID abc EI Q
0 1 0 rg 0 48 96 48 re f
endstream
endobj
%%EOF
)");
    auto im=decode_image(pdf);
    auto pixel=[&](unsigned x,unsigned y,unsigned c){return im.pixels.at(((y*im.height/4)*im.width+x*im.width/4)*4+c);};
    check(pixel(1,1,1)==255&&pixel(1,1,0)==0);
    check(pixel(3,3,0)=='c'&&pixel(3,3,2)=='a');
    auto t=decode_thumbnail(pdf,72).bitmap;
    check(t.width==72&&t.height==72);
    auto xml=bytes(R"(<FixedPage Width="100" Height="80">
    <FixedPage.Resources><ResourceDictionary>
    <SolidColorBrush x:Key="b" Color="#80FF0000"/>
    </ResourceDictionary></FixedPage.Resources>
    <Path Fill="{StaticResource b}" Data="M0,0 H100 V80 H0 Z"/>
    <Glyphs OriginX="10" OriginY="30" FontRenderingEmSize="16" UnicodeString="A"/>
    </FixedPage>)");
    auto zipPage=zip({{"[Content_Types].xml",bytes("<Types/>")},{"Pages/1.fpage",xml}});
    Bytes utf16{255,254};
    for(auto c:xml)word(utf16,c,2);
    auto base=decode_image(zipPage);
    check(base.pixels.at(0)>90&&base.pixels.at(0)<180&&base.pixels.at(2)==255);
    for(const auto& page:{xml,utf16}){
        check(decode_image(page).pixels==base.pixels);
        check(decode_thumbnail(page,64).bitmap.pixels==decode_thumbnail(zipPage,64).bitmap.pixels);
    }
}
void djvu(){
    auto chunk=[](Bytes& dest,std::string_view id,const Bytes& payload){
        add(dest,bytes(id));be(dest,unsigned(payload.size()));add(dest,payload);
        if(payload.size()&1)dest.push_back(0);
    };
    auto book=[&](bool padded,bool last){
        auto blank=bytes("DJVU");
        chunk(blank,"INFO",{0,16,0,10,24,0,44,1,22,1});
        auto image=blank;
        chunk(image,"BG44",{0,10,129,2,0,8,0,5,0,255});
        chunk(image,"BG44",padded?Bytes{1,4,255}:Bytes{1,4});
        if(!last)chunk(image,"BG44",{2,1,255});
        auto volume=bytes("DJVM");
        chunk(volume,"FORM",image);chunk(volume,"FORM",blank);
        auto data=bytes("AT&T");
        chunk(data,"FORM",volume);return data;
    };
    auto data=book(false,false),reference=book(true,false);
    auto s=parse_scene(data);
    check(s.pages==2);
    for(unsigned edge:{0,8}){
        auto a=s.draw(0,edge),b=s.draw(1,edge);
        check(a.pixels==parse_scene(reference).draw(0,edge).pixels);
        check(a.pixels!=b.pixels&&b.pixels==Bytes(edge?160:640,255));
        check(a.pixels==s.draw(0,edge).pixels);
    }
    auto broken=book(false,true);
    reject([&]{parse_scene(broken).draw(0,8);});
}
void cad(){
    auto dxf=[](std::string s){
        auto data=bytes("0\nSECTION\n2\nENTITIES\n0\nLINE\n10\n0\n20\n0\n11\n100\n21\n0\n"
            "0\nTEXT\n10\n3\n20\n12\n40\n10\n1\n"+s+"\n0\nENDSEC\n0\nEOF\n");
        return decode_thumbnail(data,256).bitmap.pixels;
    };
    check(dxf("25%%d %%P2 %%C8")==dxf("25\\U+00B0 \\U+00B12 \\U+23008"));
    Bytes e(88);le(e,0,1);le(e,4,88);le(e,16,99);le(e,20,79);le(e,40,0x464d4520);
    Bytes text(128);le(text,0,97);le(text,4,128);le(text,36,2);
    for(unsigned i=0;i<2;++i){
        unsigned base=40+i*40;
        le(text,base,8);le(text,base+4,20+i*30);le(text,base+8,2);le(text,base+12,120+i*4);
        le(text,120+i*4,i?0x04310430:0x04110410);
    }
    add(e,text);
    for(unsigned p:{14,20,0,0,20})word(e,p);
    le(e,48,unsigned(e.size()));
    auto m=displayList(e);
    check(m.find("\xd0\x90\xd0\x91")!=std::string::npos&&m.find("\xd0\xb0\xd0\xb1")!=std::string::npos);
}
void colour(){
    JxlInfo j;
    j.width=521;j.height=505;j.xyb=false;j.alpha=8;
    jxl::Planes p(4);
    for(auto& plane:p){
        plane.w=j.width;plane.h=j.height;plane.allocate();
    }
    for(unsigned depth:{8,12,16}){
        j.depth=depth;
        for(unsigned c=0;c<4;++c)for(unsigned i=0;i<p[c].data.size();++i)
            p[c].data[i]=int((i*(1+2*c))%((1u<<(c==3?8:depth))+2))-1;
        j.transfer=depth==8?13:1;
        auto image=jxl::colorDisplay(j,p,{});
        ScopedDecodePolicy scalar({true,true});
        check(image.pixels==jxl::colorDisplay(j,p,{}).pixels);
    }
}
}
int main(){
    try{rawTests();pages();djvu();cad();colour();}
    catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
