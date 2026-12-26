#include "gif.hpp"
#include "heif_icc.hpp"
#include "j2k.hpp"
#include "jpeg.hpp"
#include "professional.hpp"
#include "thumbnail_rows.hpp"
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <string>
#include "stage40_patterns.hpp"
using namespace cpv;
using namespace patterns;
namespace {
float sample(const Bytes& data,float headroom=0){
    check(hdr_signature(data),"HDR detection");
    std::vector<float> f;
    auto im=decode_hdr(data,{0,1,false,&f,headroom});
    check(f.size()==256&&im.width==8&&im.height==8,"linear geometry");
    for(unsigned i=0;i<256;i+=4)check(f[i]==f[0]&&f[i+1]==f[0]&&f[i+2]==f[0]&&f[i+3]==1,"uniform gray");
    return f[0];
}
void maps(){
    auto iso=[](unsigned base,unsigned alt){
        Bytes m;append(m,"urn:iso:std:iso:ts:21496:-1");m.push_back(0);
        put(m,0);m.push_back(64);
        for(auto v:{base,alt,2u,2u,1u,0u,0u}){put(m,v);put(m,1);}
        return mpf(m,226);
    };
    float base=std::pow((128/255.f+.055f)/1.055f,2.4f);
    for(bool reverse:{false,true}){
        auto data=reverse?iso(3,1):iso(1,3);
        for(float room:{1.f,2.f,4.f,8.f,16.f}){
            float ratio=std::clamp(room/2,1.f,4.f)/(reverse?4.f:1.f);
            check(std::abs(sample(data,room)-ratio*base)<1e-5,"ISO headroom");
        }
    }
    Bytes m;append(m,"http://ns.adobe.com/xap/1.0/");m.push_back(0);
    append(m,"<rdf:Description xmlns:x = 'http://ns.adobe.com/hdr-gain-map/1.0/' x:BaseRenditionIsHDR = 'True' "
        "x:GainMapMin='2' x:GainMapMax='2' x:OffsetHDR='0.25' x:OffsetSDR='0.0625'>"
        "<x:HDRCapacityMax> 2 </x:HDRCapacityMax></rdf:Description>");
    check(std::abs(sample(mpf(m,225),1)-base/4)<1e-5,"inverse Adobe gain");
    const auto padded=mpf(m,225,24);
    check(std::abs(sample(padded,1)-base/4)<1e-5,"padded gain");
    check(decode_hdr(padded,{}).pixels[0]==66,"HDR base to SDR");
    check(!hdr_signature(mpf(m,225,4097)),"gap limit");
}
void extension(){
    Bytes b{255,216};
    auto box=[&](std::string_view name,const Bytes& data,unsigned seq=1,unsigned size=0){
        Bytes body{'J','P',0,1};put(body,seq);put(body,8+(size?size:unsigned(data.size())));
        append(body,name);body.insert(body.end(),data.begin(),data.end());marker(b,235,body);
    };
    Bytes f;append(f,"jpxt");put(f,0);append(f,"jpxt");append(f,"irfp");box("ftyp",f);
    Bytes table{8};for(unsigned i=0;i<256;++i)put(table,256*i,2);
    box("TONE",table);
    Bytes spec;put(spec,10);append(spec,"LPTS");put(spec,0,2);put(spec,11);append(spec,"OCON");put(spec,0x820000,3);
    box("SPEC",spec);
    auto residual=jpeg({255,216},true);
    box("RESI",Bytes(residual.begin(),residual.begin()+17),1,unsigned(residual.size()));
    check(!hdr_signature(jpeg(b)),"incomplete residual");
    box("RESI",Bytes(residual.begin()+17,residual.end()),2,unsigned(residual.size()));
    check(std::abs(sample(jpeg(b))-129*256/65535.f)<1.e-6,"additive residual");
    check(decode_jpeg(jpeg(b)).pixels[0]==128,"unmodified SDR");
}
void gray(){
    Bytes profile(160);
    set(profile,0,160);profile[8]=4;set(profile,12,0x6d6e7472);set(profile,16,0x47524159);
    set(profile,20,0x58595a20);set(profile,36,0x61637370);
    set(profile,128,1);set(profile,132,0x6b545243);set(profile,136,144);set(profile,140,14);
    set(profile,144,0x63757276);set(profile,152,1);profile[156]=1;
    Bytes app;append(app,"ICC_PROFILE");app.insert(app.end(),{0,1,1});
    app.insert(app.end(),profile.begin(),profile.end());
    Bytes b{255,216};marker(b,226,app);
    check(std::abs(sample(jpeg(b))-128/255.f)<1.e-6,"gray TRC");
}
void precision(){
    // Offline test patterns, 8x8 half gray and 4x2 signed grayscale.
    const Bytes xr{73,73,188,1,32,0,0,0,36,195,221,111,3,78,254,75,177,133,61,119,118,141,
        201,62,0,0,0,0,0,0,0,0,8,0,1,188,1,0,16,0,0,0,8,0,
        0,0,2,188,4,0,1,0,0,0,0,0,0,0,128,188,4,0,1,0,0,0,
        8,0,0,0,129,188,4,0,1,0,0,0,8,0,0,0,130,188,11,0,1,0,
        0,0,0,0,128,63,131,188,11,0,1,0,0,0,0,0,128,63,192,188,4,0,
        1,0,0,0,134,0,0,0,193,188,4,0,1,0,0,0,56,0,0,0,0,0,
        0,0,87,77,80,72,79,84,79,0,17,68,192,4,0,7,0,7,0,128,32,8,
        0,0,1,0,0,0,8,0,20,255,255,0,0,1,1,133,123,224,0,0,0,1,
        2,0,0,0,0,0,0,0,0,0,0,1,3,72};
    check(sample(xr)==1.5f,"linear JPEG XR above white");
    const Bytes jp{255,79,255,81,0,41,0,0,0,0,0,4,0,0,0,2,0,0,0,0,0,0,
        0,0,0,0,0,4,0,0,0,2,0,0,0,0,0,0,0,0,0,1,135,1,
        1,255,82,0,12,0,0,0,1,0,0,4,4,0,1,255,92,0,4,64,64,255,
        100,0,37,0,1,67,114,101,97,116,101,100,32,98,121,32,79,112,101,110,74,80,
        69,71,32,118,101,114,115,105,111,110,32,50,46,53,46,52,255,144,0,10,0,0,
        0,0,0,27,0,1,255,147,223,128,80,12,83,22,116,9,58,72,240,61,63,255,
        217};
    const Bytes ht{255,79,255,81,0,41,64,0,0,0,0,4,0,0,0,2,0,0,0,0,0,0,
        0,0,0,0,0,4,0,0,0,2,0,0,0,0,0,0,0,0,0,1,135,1,
        1,255,80,0,8,0,2,0,0,0,2,255,82,0,12,0,2,0,1,0,5,4,
        4,64,1,255,92,0,19,32,72,80,80,80,80,80,80,80,80,80,80,80,80,72,
        72,72,255,100,0,23,0,1,79,112,101,110,74,80,72,32,86,101,114,32,48,46,
        51,51,46,48,46,255,144,0,10,0,0,0,0,0,55,0,1,255,147,192,37,247,
        0,199,116,0,0,0,0,192,18,128,176,1,7,116,0,192,38,128,77,0,148,26,
        242,0,66,52,0,103,195,1,1,116,0,236,0,1,116,0,255,217};
    for(auto input:{jp,ht}){
        auto image=decode_j2k(input);
        Bytes profile(160);
        set(profile,0,160);profile[8]=4;set(profile,12,0x6d6e7472);set(profile,16,0x47524159);
        set(profile,20,0x58595a20);set(profile,36,0x61637370);
        set(profile,128,1);set(profile,132,0x6b545243);set(profile,136,144);set(profile,140,14);
        set(profile,144,0x63757276);set(profile,152,1);profile[156]=1;
        Bytes file{0,0,0,12,106,80,32,32,13,10,135,10};
        put(file,20);append(file,"ftypjp2 ");put(file,0);append(file,"jp2 ");
        put(file,179);append(file,"jp2h");put(file,171);append(file,"colr");
        file.insert(file.end(),{2,0,0});file.insert(file.end(),profile.begin(),profile.end());
        put(file,unsigned(input.size()+8));append(file,"jp2c");file.insert(file.end(),input.begin(),input.end());
        auto managed=decode_j2k(file);
        check(managed.pixels[0]==188&&managed.pixels[3]==255,"JP2/JPH gray profile");
        const int values[]={0,1,-3,127,-128,-39,-1,113};
        for(unsigned i=0;i<8;++i)check(image.pixels.at(4*i)==128+values[i],"signed wavelet");
    }
}
void rows(){
    // Large alpha divisors exercise exact correction at half-byte
    // thresholds. Horizontal and vertical scales are both fractional.
    for(unsigned edge:{0u,31u,64u,89u,97u,173u,257u}){
        const unsigned w=edge?307:2039,h=edge?193:1801;
        if(!edge)edge=193;
        Image source{w,h,Bytes(4*w*h)};
        for(unsigned i=0;i<source.pixels.size();++i)source.pixels[i]=std::uint8_t((i*13)^(i>>5));
        for(bool alpha:{true,false}){
            ThumbnailRows rows(w,h,edge,{},{});if(alpha)rows.batch<4,true>(source.pixels,w*4,h);
            else rows.batch<4,false>(source.pixels,w*4,h);
            const auto out=rows.finish();
            for(unsigned y=0;y<out.height;++y)for(unsigned x=0;x<out.width;++x){
                std::uint64_t sum[4]{};
                for(unsigned j=y*h/out.height;j*out.height<(y+1)*h;++j)
                    for(unsigned i=x*w/out.width;i*out.width<(x+1)*w;++i){
                        auto dx=std::min((i+1)*out.width,(x+1)*w)-std::max(i*out.width,x*w);
                        auto dy=std::min((j+1)*out.height,(y+1)*h)-std::max(j*out.height,y*h);
                        auto p=source.pixels.data()+4*(j*w+i);
                        auto weight=std::uint64_t(dx)*dy*(alpha?p[3]:255);
                        for(unsigned c=0;c<3;++c)sum[c]+=weight*p[c];
                        sum[3]+=weight*255;
                    }
                for(unsigned c=0;c<4;++c)check(out.pixels[4*(y*out.width+x)+c]==(sum[c]+w*h*255/2)/(w*h*255),"area integral");
            }
        }
    }
}
}
int main(){
    try{maps();extension();gray();precision();rows();}
    catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
