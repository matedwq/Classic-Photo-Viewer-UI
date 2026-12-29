#include "image_decode.hpp"
#include "scientific_pair.hpp"
#include "thumbnail_decode.hpp"
#include "decode_policy.hpp"
#include <algorithm>
#include <iostream>
#include <stdexcept>
namespace {
using namespace cpv;
using V=std::vector<std::uint8_t>;
using S=std::string_view;
void check(bool ok,const char* msg){if(!ok)throw std::runtime_error(msg);}
void put(V& b,size_t pos,S text){
    check(pos+text.size()<=b.size(),"test range");
    std::copy(text.begin(),text.end(),b.begin()+pos);
}
void le(V& b,unsigned x,unsigned count=4){
    for(unsigned i=0;i<count;++i){b.push_back(uint8_t(x));x>>=8;}
}
void wide(V& b,S s){
    le(b,unsigned(s.size()));
    for(char c:s)le(b,uint8_t(c),2);
}
void reject(const V& b){
    try{(void)decode_image(b);}catch(const std::exception&){return;}
    throw std::runtime_error("invalid image decoded");
}
void verify(const V& b,unsigned w,unsigned h,unsigned first){
    auto im=decode_image(b);
    check(im.width==w&&im.height==h&&im.pixels.at(0)==first,"full image");
    for(unsigned edge:{1u,96u,128u,256u,512u,1024u}){
        auto t=decode_thumbnail(b,edge).bitmap;
        check(t.width&&t.height&&std::max(t.width,t.height)<=edge,"thumbnail");
        if(edge>=std::max(w,h))check(im.pixels==t.pixels,"opaque thumbnail");
    }
}
void stacks(){
    std::string header="\t\nics_version\t2.0\nlayout order bits x y z\nlayout sizes 16 2 1 2\n"
                       "representation format integer\nrepresentation byte_order 2 1\nend\n";
    V b(header.begin(),header.end());
    b.insert(b.end(),{0,0,255,255,0,4,0,1});
    verify(b,2,1,0);
    auto scene=science::parse(TiffInput(b));
    check(scene.pages==2&&scene.draw(1,0).pixels[0]==255,"ICS endian or pages");
    b.pop_back();reject(b);
    auto calendar=S("BEGIN:VCALENDAR\r\nVERSION:2.0\r\nEND:VCALENDAR\r\n");
    check(!science::signature({reinterpret_cast<const uint8_t*>(calendar.data()),calendar.size()}),"calendar");
    S xml=R"(<LMSDataContainerHeader Version="2"><Element><Data><Image><ImageDescription><Channels><ChannelDescription DataType="0" Resolution="8" BytesInc="0"/></Channels><Dimensions><DimensionDescription DimID="1" NumberOfElements="2" BytesInc="1"/><DimensionDescription DimID="2" NumberOfElements="2" BytesInc="2"/><DimensionDescription DimID="3" NumberOfElements="2" BytesInc="4"/></Dimensions></ImageDescription></Image></Data><Memory Size="8" MemoryBlockID="MemBlock_7"/></Element></LMSDataContainerHeader>)";
    b.clear();
    le(b,112);le(b,unsigned(xml.size()*2+5));b.push_back('*');wide(b,xml);
    le(b,112);le(b,34);b.push_back('*');le(b,8,8);b.push_back('*');wide(b,"MemBlock_7");
    b.insert(b.end(),{0,1,2,255,255,2,1,0});
    verify(b,2,2,0);
    auto slide=science::parse(TiffInput(b));
    check(slide.pages==2&&slide.draw(1,0).pixels.front()==255,"LIF pages");
    b.pop_back();reject(b);
}
void nitf(){
    const unsigned base=404;
    V b(base+500,' ');
    put(b,0,"NITF02.10");b[296]='0';put(b,342,"0000000009160004040010005000000000012");
    put(b,base,"IM");b[base+290]='0';
    put(b,base+333,"0000000200000002INTRGB     VIS     08R 0NC3");
    for(unsigned i=0;i<3;++i)b[base+376+13*i+12]='0';
    put(b,base+415,"0B000100010002000208");
    b.insert(b.end(),{0,4,7,10,1,5,8,11,3,6,9,12});
    verify(b,2,2,3);
    auto im=decode_image(b);
    check(im.pixels[1]==1&&im.pixels[2]==0&&im.pixels[12]==12,"band order");
    auto multi=b;
    put(multi,base+352,"MULTI   ");
    for(unsigned i=0;i<3;++i)multi[base+376+13*i]="RGB"[i];
    check(decode_image(multi).pixels==im.pixels,"labelled MULTI colour");
    auto mask=b;
    put(mask,base+373,"NM");
    put(mask,369,"0000000015");
    mask.resize(base+500);
    mask.insert(mask.end(),{0,0,0,15,0,4,0,0,0,8,127,255,255,255,255});
    verify(mask,2,2,127);
    // The single-component 16 x 16 wavelet fixture from stage 57
    // reconstructs index 128. Only the enclosing image has a palette.
    const V wavelet{
        255,79,255,81,0,41,0,0,0,0,0,16,0,0,0,16,0,0,0,0,0,0,0,0,
        0,0,0,16,0,0,0,16,0,0,0,0,0,0,0,0,0,1,7,1,1,
        255,82,0,12,0,0,0,1,0,1,4,4,0,1,
        255,92,0,7,32,64,72,72,80,
        255,93,0,8,0,64,64,72,72,80,
        255,144,0,10,0,0,0,0,0,16,0,1,255,147,0,0,255,217};
    V indexed(base+1250,' ');
    put(indexed,0,"NITF02.10");indexed[296]='0';
    put(indexed,342,"0000000017500004040010012500000000096");
    put(indexed,base,"IM");indexed[base+290]='0';
    put(indexed,base+333,"0000001600000016INTRGB/LUT VIS     08R 0C8N0001LU      N   300256");
    indexed[base+398+128]=20;
    indexed[base+398+256+128]=40;
    indexed[base+398+512+128]=60;
    put(indexed,base+1166,"0B000100010016001608");
    indexed.insert(indexed.end(),wavelet.begin(),wavelet.end());
    verify(indexed,16,16,60);
    auto tiny=decode_thumbnail(indexed,1).bitmap;
    check(tiny.pixels[0]==60&&tiny.pixels[1]==40&&tiny.pixels[2]==20,"C8 mapped colour");
    auto v2=b;
    put(v2,0,"NITF02.00");v2[base+371]='N';
    check(decode_image(v2).pixels==im.pixels,"2.0 ICORDS");
    put(v2,280,"999998");put(v2,base+284,"999998");
    v2.insert(v2.begin()+base+290,40,' ');
    v2.insert(v2.begin()+286,40,' ');
    put(v2,342+40,"000000000996000444001000540");
    verify(v2,2,2,3);
    check(decode_image(v2).pixels==im.pixels,"2.0 security field offsets");
    v2[base+40+40+290]='1';reject(v2);
    b.pop_back();reject(b);
}
void marker(V& b,unsigned tag,const V& v){
    b.insert(b.end(),{255,uint8_t(tag),uint8_t((v.size()+2)>>8),uint8_t(v.size()+2)});
    b.insert(b.end(),v.begin(),v.end());
}
void wavelets(){
    V b{255,160};
    V filter(26);filter[0]=filter[1]=3;
    marker(b,164,filter);
    marker(b,165,V(387));
    marker(b,162,{0,255,0,32,0,32,0,0,97,0,0,1,0,0,0});
    V huffman(18);huffman[1]=1;huffman[17]=1;
    marker(b,166,huffman);
    for(int i=0;i<3;++i)marker(b,163,{0});
    b.insert(b.end(),{255,161});
    verify(b,32,32,97);b.pop_back();reject(b);
    b={'P','G','F',118};
    le(b,16);le(b,16);le(b,16);
    b.insert(b.end(),{1,0,8,1,1,8,0,0});
    le(b,10);le(b,2,2);
    // Zero coefficients, eleven increasing runs and the terminal remainder.
    le(b,1|(1u<<5)|(27u<<6));le(b,1u|(8u<<1)|(1u<<15));
    verify(b,16,16,128);
    b.pop_back();reject(b);
}
void textures(){
    V dds(128);
    put(dds,0,"DDS ");dds[4]=124;dds[12]=dds[16]=4;dds[76]=32;dds[80]=4;
    put(dds,84,"DXT2");dds.resize(136,136);
    le(dds,0x4000,2);le(dds,0,2);le(dds,0);
    auto im=decode_image(dds);
    check(im.pixels[3]==136&&im.pixels[2]>=122&&im.pixels[2]<=125,"DXT2 associated alpha");
    check(decode_thumbnail(dds,4).bitmap.pixels[2]==66,"DDS thumbnail");
    V ktx{171,75,84,88,32,50,48,187,13,10,26,10};
    ktx.resize(132);ktx[16]=1;ktx[20]=ktx[24]=4;ktx[36]=ktx[40]=1;
    ktx[48]=104;ktx[52]=28;ktx[80]=132;ktx[88]=ktx[96]=16;
    ktx[104]=28;ktx[114]=24;ktx[116]=162;ktx[120]=ktx[121]=3;ktx[124]=16;
    ktx.insert(ktx.end(),{252,253,255,255,255,255,255,255,0,0,0,0,255,255,255,255});
    verify(ktx,4,4,255);
    ktx[124]=8;reject(ktx);
}
void mapping(){
    V b{255,216};
    marker(b,247,{8,0,1,0,2,1,1,17,0});
    marker(b,248,{2,7,3,20,90,40});
    marker(b,248,{3,7,3,40,30,60});
    marker(b,218,{1,1,7,0,0,0});
    b.insert(b.end(),{192,255,217});
    verify(b,2,1,40);
    check(decode_image(b).pixels[1]==90,"JPEG-LS mapping table");
    b[b.size()-7]=9;reject(b);
}
void fits(){
    V b(2880,' ');
    unsigned i=0;
    for(auto card:{"SIMPLE  = T","BITPIX  = 8","NAXIS   = 3","NAXIS1  = 0","NAXIS2  = 2",
                   "NAXIS3  = 1","GROUPS  = T","PCOUNT  = 1","GCOUNT  = 2","END"})put(b,80*i++,card);
    b.insert(b.end(),{255,0,9,255,9,0});b.resize(5760);
    verify(b,2,1,0);
    auto scene=science::parse(TiffInput(b));
    check(scene.pages==2&&scene.draw(1,0).pixels.front()==255,"group parameters");
}
}
int main()try{
    stacks();nitf();wavelets();textures();mapping();fits();
    std::cout<<"Stage 64 stacks, wavelets, mapping and random groups passed\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
