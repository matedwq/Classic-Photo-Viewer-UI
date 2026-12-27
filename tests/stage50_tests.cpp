#include "avif_container.hpp"
#include "bmff.hpp"
#include "camera_codec.hpp"
#include "hevc_color.hpp"
#include "image_decode.hpp"
#include "png.hpp"
#include "thumbnail_decode.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {
using namespace cpv;
using Buffer=std::vector<std::uint8_t>;
void check(bool ok,const char* what){if(!ok)throw std::runtime_error(what);}
template<class F> void rejects(F fn){
    try{fn();}catch(const std::exception&){return;}
    throw std::runtime_error("expected rejection");
}
Buffer bytes(const std::string& s){return {s.begin(),s.end()};}
std::string binary(std::string_view hex){
    std::string out;
    for(std::size_t i=0;i<hex.size();i+=2)
        out+=char(std::stoul(std::string(hex.substr(i,2)),nullptr,16));
    return out;
}
void encrypted_page(){
    // Independent ISO 32000-2 fixture. The one-page source is a red
    // rectangle, with an empty user password and restricted printing.
    const auto payload=binary("ec4ce5780a80a1a21ee1eddf5eb0103971ada250dc5ab1522c289ce91faa60e005b91a94c46a134670c7ff325ec701160a2ad23c5087508537facd8cdf1e9891");
    const std::string security="<</Filter/Standard/R 6/V 5/Length 256/P -3900/EncryptMetadata true/StmF/StdCF/StrF/StdCF/CF<</StdCF<</AuthEvent/DocOpen/CFM/AESV3/Length 32>>>>/O<F3B0D6506E480846B1C486E4EA7CB33E7672D4119CF235F2489301831EADEEA0DC296F0B1347BB50147820305F6AB752>/U<5F256CA18193418F63B4A175EAC167A92B8BCE92FFD9ACB98A6A9A116FDD57E7D9117284E9C13EA2097E6A94F174A4A9>/OE<904688E2FA682AF3D75BF6DBA33C53E66703F6F3B1A157FF37BF3F81C1A9C699>/UE<B2C78F97CC3617FF7AB3D9D0B63C8B4DD762392261768D5509A3BE06D78EF7B2>/Perms<D44334E2CE5B2A988A52EB455B225D1C>>>";
    const std::string prefix="%PDF-1.7\n1 0 obj <</Type/Catalog/Pages 2 0 R>> endobj\n"
        "2 0 obj <</Type/Pages/Count 1/Kids[4 0 R]>> endobj\n"
        "4 0 obj <</Type/Page/MediaBox[0 0 64 32]/Parent 2 0 R/Resources<<>>/Contents 5 0 R>> endobj\n"
        "5 0 obj <</Length 64>> stream\n"+payload+"\nendstream\nendobj\n";
    for(bool indirect:{false,true}){
        std::string pdf=prefix;
        if(indirect)pdf+="6 0 obj "+security+"\nendobj\n";
        pdf+="trailer\n<</Size 7/Root 1 0 R/ID[<C3BDC2A3C2B1C2AC4F05C2807929C3B7><D2242FF0918C00086980A10F825C4209>]/Encrypt"+(indirect?std::string(" 6 0 R"):security)+">>\n%%EOF";
        auto im=decode_image(bytes(pdf));
        auto mid=im.pixels.data()+4*((im.height/2)*im.width+im.width/2);
        check(im.width==128&&im.height==64&&mid[0]<5&&mid[1]<5&&mid[2]>250,"R6 page");
        check(decode_thumbnail(bytes(pdf),96).bitmap.width==96,"R6 thumbnail");
        for(std::string key:{"/U<","/Perms<"}){
            auto altered=pdf;
            auto& digit=altered.at(pdf.find(key)+key.size());
            digit=digit=='0'?'1':'0';
            rejects([&]{decode_image(bytes(altered));});
            rejects([&]{decode_thumbnail(bytes(altered),96);});
        }
    }
}
void calibrated_page(){
    const std::string draw="q 64 0 0 32 0 0 cm /X Do Q";
    auto pdf=bytes("%PDF-1.4\n1 0 obj<</Type/Catalog/Pages 2 0 R>>endobj\n"
        "2 0 obj<</Type/Pages/Kids[3 0 R]/Count 1>>endobj\n"
        "3 0 obj<</Type/Page/Parent 2 0 R/MediaBox[0 0 64 32]/Resources<</XObject<</X 5 0 R>>>>/Contents 4 0 R>>endobj\n"
        "4 0 obj<</Length "+std::to_string(draw.size())+">>stream\n"+draw+"\nendstream\nendobj\n"
        "5 0 obj<</Type/XObject/Subtype/Image/Width 2/Height 1/BitsPerComponent 1"
        "/ColorSpace[/Indexed [/CalRGB <</WhitePoint[.95047 1 1.08883]/Gamma[1 1 1]"
        "/Matrix[.412456 .212673 .019334 .357576 .715152 .119192 .180438 .072175 .950304]>>]"
        " 1 <800000008000>]/Length 1>>stream\n@\nendstream\nendobj\ntrailer <</Root 1 0 R>>\n%%EOF");
    auto im=decode_image(pdf);
    auto p=im.pixels.data()+4*(im.width*(im.height/2)+im.width/8);
    auto q=p+4*(im.width*3/4);
    check(std::abs(p[2]-188)<=2&&p[1]<3&&std::abs(q[1]-188)<=2&&q[2]<3,"indexed CalRGB");
}
void bmp(){
    Buffer b(65);
    auto put=[&](unsigned p,unsigned v){
        for(unsigned i=0;i<4;++i)b[p+i]=std::uint8_t(v>>(8*i));
    };
    b[0]='B';b[1]='M';put(2,78);put(10,54);put(14,40);put(18,2);put(26,1|(24<<16));put(34,24);
    b[54]=91;b[62]=13;
    for(unsigned h:{3u,0u-3u}){
        put(22,h);
        rejects([&]{decode_bmp(b);});
        bool partial=false;
        auto im=decode_bmp_for_display(b,partial);
        check(partial&&im.pixels[h==3?16:0]==91&&im.pixels[8]==13&&im.pixels[15]==0&&
              im.pixels[h==3?3:19]==0,"truncated BMP row");
        check(decode_thumbnail(b,96).bitmap.height==3,"partial BMP thumbnail");
    }
    b.assign(512,0);
    b[0]='B';b[1]='M';put(2,100);put(10,54);put(14,40);put(18,4);put(22,2);
    put(26,1|(8<<16));put(30,1);put(34,458);put(46,64);put(50,64);
    b[152]=63;
    put(160,40);put(164,4);put(168,2);put(172,1|(8<<16));put(180,8);
    bool partial=false;
    auto im=decode_bmp_for_display(b,partial);
    check(partial&&im.pixels[16]==255&&im.pixels[18]==255&&im.pixels[0]==0,"orphaned BMP indices");
    b[153]=64;
    rejects([&]{decode_bmp_for_display(b,partial);});
}
void interrupted_png(){
    // Complete IDAT followed by an interrupted, preallocated tail.
    auto b=bytes(binary("89504e470d0a1a0a0000000d4948445200000010000000100802000000909168360000001649444154789c63504afb4f126218d530aa61f86a0000011a87102e0b7754"));
    b.resize(160000,0);
    auto png=decode_png_for_display(b);
    check(png.image.width==16&&png.image.height==16&&png.partial,"PNG prefix");
    check(decode_thumbnail(b,128).bitmap.width==16,"PNG zero tail thumbnail");
}
void quattro(){
    raw::Sensor s;
    s.width=5888;s.height=3672;s.stacked_rgb=s.subsampled_rg=true;
    s.black.assign(3,2047);s.white.fill(16383);
    s.samples.resize(std::size_t(s.width)*s.height*3,4000);
    auto p=[&](unsigned x,unsigned y){return s.samples.data()+3*(std::size_t(y)*s.width+x);};
    for(unsigned y=24;y<=3640;y+=8)for(unsigned x=224;x<=5632;x+=32)
        p(x,y)[0]=p(x,y)[1]=2400;
    p(222,24)[0]=5000;
    raw::camera::calibrate_quattro(s);
    check(p(224,24)[0]>3990&&p(224,24)[0]<4050&&p(224,24)[1]==4000&&
          p(224,24)[2]==4000&&p(222,24)[0]==5000,"masked Quattro sites");
    p(224,24)[0]=2450;
    raw::camera::calibrate_quattro(s);
    check(p(224,24)[0]==2450,"already calibrated Quattro layer");
}
void avif(){
    const auto group=binary("000000106674797061766966000000000000000c6d65746100000000000000096d64617440");
    auto two=bytes(group+group);
    check(first_avif_file(two).size()==group.size(),"AVIF concatenation boundary");
    rejects([&]{parse_bmff(two);});
    two[group.size()+11]='s';
    check(first_avif_file(two).size()==two.size(),"AVIS cannot be split");
    two=bytes(group+group);two.pop_back();
    rejects([&]{first_avif_file(two);});
}
void hdr(){
    // Check every 12-bit neutral against analytic PQ and HLG, including
    // the SDR shoulder. Reference white is 203 cd/m2.
    HevcVisiblePicture p;p.bit_depth=12;p.chroma=0;
    auto& plane=p.planes[0];plane.width=4096;plane.height=1;
    for(unsigned i=0;i<4096;++i)plane.samples.push_back(std::uint16_t(i));
    for(unsigned transfer:{16u,18u}){
        auto im=hevc_to_bgra(p,{9,0,9,transfer,true,true});
        for(unsigned i=0;i<4096;++i){
            double code=i/4095.,value;
            if(transfer==16){
                double m=std::pow(code,1./78.84375);
                value=10000./203*std::pow(std::max(m-.8359375,0.)/(18.8515625-18.6875*m),1./.1593017578125);
            }else{
                double scene=code<=.5?code*code/3:(std::exp((code-.55991073)/.17883277)+.28466892)/12;
                value=1000./203*std::pow(scene,1.2);
            }
            if(value>.75)value=1-.25/(4*value-2);
            auto expected=int(std::round(255*(value<=.0031308?12.92*value:1.055*std::pow(value,1./2.4)-.055)));
            for(unsigned c=0;c<3;++c)check(std::abs(im.pixels[4*i+c]-expected)<=1,"PQ/HLG ramp");
            check(im.pixels[4*i+3]==255,"ramp alpha");
        }
    }
}
}
int main()try{
    encrypted_page();calibrated_page();bmp();avif();hdr();interrupted_png();quattro();
    std::cout<<"PDF R6, colour, partial BMP/PNG, AVIF boundaries, Quattro and HDR ramps passed\n";
}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
