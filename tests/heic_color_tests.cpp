#include "heif_icc.hpp"
#include "heif_direct.hpp"
#include "hevc_dequant.hpp"
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
using namespace cpv;
using B=std::vector<std::uint8_t>;
void check(bool ok){if(!ok)throw std::runtime_error("HEIC color/scaling mismatch");}
void put(B& b,unsigned p,unsigned v){
    for(unsigned i=0;i<4;++i)b.at(p+i)=std::uint8_t(v>>(24-8*i));
}
void fixed(B& b,unsigned p,double x){put(b,p,static_cast<unsigned>(std::lround(x*65536)));}
B display_profile(){
    B b(296);
    put(b,0,unsigned(b.size()));b[8]=4;put(b,12,fourcc('m','n','t','r'));
    put(b,16,fourcc('R','G','B',' '));put(b,20,fourcc('X','Y','Z',' '));put(b,36,fourcc('a','c','s','p'));
    put(b,128,6);
    // Synthetic D50-adapted Display P3 primary columns with a shared sRGB curve.
    constexpr double primaries[3][3]={{.5151,.2412,-.00105},{.292,.6922,.0419},{.1571,.0666,.7840}};
    for(unsigned i=0;i<3;++i){
        const char c="rgb"[i];unsigned p=132+12*i,q=204+20*i;
        put(b,p,fourcc(c,'X','Y','Z'));put(b,p+4,q);put(b,p+8,20);
        put(b,q,fourcc('X','Y','Z',' '));
        for(unsigned k=0;k<3;++k)fixed(b,q+8+4*k,primaries[i][k]);
        put(b,p+36,fourcc(c,'T','R','C'));put(b,p+40,264);put(b,p+44,32);
    }
    put(b,264,fourcc('p','a','r','a'));put(b,272,3u<<16);
    const double params[]={2.4,1/1.055,.055/1.055,1/12.92,.04045};
    for(unsigned k=0;k<5;++k)fixed(b,276+4*k,params[k]);
    return b;
}
void color(){
    const auto bytes=display_profile();HeifColor color; color.type=fourcc('p','r','o','f');color.profile={0,bytes.size()};
    Image im{3,1,{64,128,192,57,0,0,0,0,255,255,255,255}};
    heif_icc_to_srgb(im,bytes,&color);
    check(std::abs(int(im.pixels[0])-48)<=1&&std::abs(int(im.pixels[1])-124)<=1&&std::abs(int(im.pixels[2])-203)<=1);
    check(im.pixels[3]==57&&im.pixels[4]==0&&im.pixels[7]==0&&im.pixels[9]==255&&im.pixels[11]==255);
    Image large{1025,513,B(1025*513*4)};
    for(std::size_t i=0;i<large.pixels.size();++i)large.pixels[i]=static_cast<std::uint8_t>(i*7+i/256);
    auto reference=large;
    heif_icc_to_srgb(reference,bytes,&color);
    heif_icc_to_srgb(large,bytes,&color,6);
    check(reference.pixels==large.pixels);
    for(unsigned p:{0,16,36,128,136,140,172,204,264,276}){
        auto bad=bytes;put(bad,p,0xffffffffu);
        try{heif_icc_to_srgb(im,bad,&color);}catch(const HeifUnsupported&){continue;}
        check(false);
    }
}
void clut(){
    // Tiny v2/v4 A2B0 profiles. Map every input channel identically to
    // normalized XYZ, then check an interior tetrahedron and the endpoints.
    for(unsigned kind=0;kind<3;++kind){
        unsigned start=144, grid=kind==0?48+768:kind==1?52+12:32+36+36+20;
        unsigned length=grid+(kind==0?24+768:kind==1?48+12:48);
        B b(start+length);
        put(b,0,unsigned(b.size()));b[8]=kind==2?4:2;
        put(b,12,fourcc('m','n','t','r'));put(b,16,fourcc('R','G','B',' '));
        put(b,20,fourcc('X','Y','Z',' '));put(b,36,fourcc('a','c','s','p'));
        put(b,128,1);put(b,132,fourcc('A','2','B','0'));put(b,136,start);put(b,140,length);
        put(b,start,kind==2?fourcc('m','A','B',' '):fourcc('m','f','t',kind?'2':'1'));
        b[start+8]=b[start+9]=3;
        if(kind==2){
            put(b,start+12,32);put(b,start+28,68);put(b,start+24,104);
            for(unsigned j=0;j<6;++j)put(b,start+32+12*j,fourcc('c','u','r','v'));
            for(unsigned j=0;j<3;++j)b[start+104+j]=2;
            b[start+120]=2;
        }else{
            b[start+10]=2;
            for(unsigned i=0;i<3;++i)fixed(b,start+12+16*i,1);
            if(kind){
                put(b,start+48,0x00020002);
                for(unsigned j=0;j<3;++j){
                    put(b,start+52+4*j,65535);
                    put(b,start+grid+48+4*j,65535);
                }
            }else for(unsigned j=0;j<768;++j)b[start+48+j]=b[start+grid+24+j]=std::uint8_t(j);
        }
        for(unsigned i=0;i<8;++i)for(unsigned c=0;c<3;++c)
            if(i&(4>>c))b[start+grid+(3*i+c)*(kind?2:1)]=128;
        MatrixIcc transform;
        read_matrix_icc(transform,b,false);
        auto v=transform.lookup({.21,.25,.17});
        check(std::abs(v[0]-(3.1338561*.21-1.6168667*.25-.4906146*.17))<1e-6);
        HeifColor color;color.profile={0,b.size()};
        Image im{2,1,{0,0,0,33,255,255,255,44}};
        heif_icc_to_srgb(im,b,&color);
        check(im.pixels[0]==0&&im.pixels[3]==33&&im.pixels[6]==255&&im.pixels[7]==44);
        b[start+(kind==2?104:10)]=255;
        bool rejected=false;
        try{read_matrix_icc(transform,b,false);}catch(const HeifUnsupported&){rejected=true;}
        check(rejected);
    }
}

void matrices(){
    HevcPicture pic;auto& s=pic.sps.core;s.scaling_enabled=true;
    auto def=hevc_intra_weights(pic);
    check(def.weight(0,2,15)==16&&def.weight(1,3,63)==115&&def.weight(0,5,1023)==115);
    s.scaling_present=true;
    for(unsigned i=0;i<4;++i)for(unsigned c=0;c<6;c+=i==3?3:1){
        HevcScalingSyntax m;m.size_id=i;m.matrix_id=c;
        if(c==0){m.explicit_mode=true;m.deltas.assign(i?64:16,1);if(i>1)m.dc_minus8=2;}
        else if(c==1)m.pred_delta=1;
        s.scaling.push_back(m);
    }
    auto explicit_set=hevc_intra_weights(pic);
    check(explicit_set.weight(0,2,0)==9&&explicit_set.weight(0,2,4)==10&&explicit_set.weight(1,2,1)==11);
    check(explicit_set.weight(0,4,0)==10&&explicit_set.weight(0,4,1)==11&&explicit_set.weight(0,5,1023)==74);
    pic.pps.scaling_present=true;pic.pps.scaling=s.scaling;
    pic.pps.scaling.front().deltas.front()=-7;
    check(hevc_intra_weights(pic).weight(0,2,0)==1);
}
}
int main(){
    try{color();clut();matrices();std::cout<<"ICC matrix/TRC and HEVC intra scaling PASS\n";}
    catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
