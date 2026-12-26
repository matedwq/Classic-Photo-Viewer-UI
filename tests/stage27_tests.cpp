#include "camera_codec.hpp"
#include <iostream>

using namespace cpv;
namespace {
using Buffer=std::vector<std::uint8_t>;
void check(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
void rejects(auto run){
    try{run();}catch(const std::runtime_error&){return;}
    throw std::runtime_error("Malformed stripe accepted");
}
void put(Buffer& b,unsigned pos,unsigned n,unsigned size=2,bool le=true){
    for(unsigned i=0;i<size;++i)b.at(pos+i)=std::uint8_t(n>>(8*(le?i:size-i-1)));
}
void pi(bool twelve){
    const unsigned w=twelve?4056:3280,h=twelve?3040:2464,block=1024;
    const unsigned pitch=twelve?6112:4128;
    Buffer b(block+32768+pitch*(h+16));
    put(b,0,0xffd8ffe1,4,false);put(b,4,224,2,false);
    std::memcpy(b.data()+6,"Exif",4);
    put(b,12,0x4d4d);put(b,14,42,2,false);put(b,16,8,4,false);
    put(b,20,2,2,false);
    auto ascii=[&](unsigned p,unsigned tag,unsigned offset,std::string_view value){
        put(b,p,tag,2,false);put(b,p+2,2,2,false);
        put(b,p+4,unsigned(value.size()+1),4,false);put(b,p+8,offset,4,false);
        std::memcpy(b.data()+12+offset,value.data(),value.size());
    };
    ascii(22,271,50,"RaspberryPi");ascii(34,272,66,twelve?"RP_imx477":"RP_imx219");
    std::memcpy(b.data()+100," gain_r=2.000 gain_b=1.250",26);
    std::memcpy(b.data()+block,"BRCM",4);
    for(auto p:{208,270}){put(b,block+p,w);put(b,block+p+2,h);}
    put(b,block+246,twelve?12:10);
    const unsigned start=block+32768;
    b[start]=12;b[start+1]=24;b[start+(twelve?2:4)]=0xe5;
    b[start+pitch*(h-1)+(twelve?3*w/2:5*w/4)-1]=255;
    check(camera_signature(b)=="RAW"&&camera_info(b).preview.size()==block,"sensor signature");
    check(broadcom_preview_size(std::span(b).first(512),b.size(),std::span(b).subspan(block,274))==block,"range");
    auto s=raw::unpack_camera(b);
    check(s.samples.size()==w*h&&s.samples[0]==(twelve?197:49)&&s.samples[1]==(twelve?398:97)&&
          s.samples.back()==(twelve?15:3),"MIPI packing or padding");
    check(s.camera.neutral[0]==.5&&s.camera.neutral[2]==.8,"capture gains");
    b[block+210]^=1;
    check(camera_signature(b).empty(),"mismatched sensor geometry");
    b[block+210]^=1;b.pop_back();
    check(camera_signature(b).empty(),"truncated sensor");
}
void stripes(){
    raw::camera::Payload p;
    std::array<Buffer,9> fields;
    for(unsigned i=0;i<9;++i){
        fields[i].resize(80);
        put(fields[i],0,i<2?17:i==2?1:2);
        p.stripes[i]={fields[i],true};
    }
    for(unsigned i=0;i<=12;++i){put(fields[0],2+4*i,4);put(fields[0],4+4*i,i);}
    Buffer stream(6);
    for(unsigned i=0;i<2;++i){
        put(fields[4],2+4*i,3*i,4);put(fields[5],4+4*i,2*i);
        put(fields[6],2+4*i,20,4);put(fields[7],2+2*i,2);put(fields[8],2+2*i,2);
    }
    // Four +1 residuals in the second band, each encoded as 0001 1.
    for(unsigned i=0;i<20;++i)if(i%5>=3)stream[3+i/8]|=std::uint8_t(1u<<(i%8));
    p.stream=stream;p.version=8;
    raw::Sensor s;s.width=2;s.height=4;s.depth=12;s.samples.resize(8);
    auto decode=[&]{raw::camera::panasonic(s,p);};
    decode();
    for(unsigned i=0;i<8;++i)check(s.samples[i]==i/4,"RW2 band position");
    put(fields[5],8,1);rejects(decode);
    put(fields[5],8,2);put(fields[4],6,1,4);rejects(decode);
    put(fields[4],6,3,4);p.stream=p.stream.first(5);rejects(decode);
}
void orientations(raw::Sensor& s){
    s.orientation=1;
    auto base=raw::render(s);
    for(unsigned o=2;o<=8;++o){
        s.orientation=o;
        auto image=raw::render(s);
        check(image.width==(o>=5?s.h:s.w)&&image.height==(o>=5?s.w:s.h),"oriented size");
        for(unsigned y=0;y<s.h;++y)for(unsigned x=0;x<s.w;++x){
            const unsigned a=s.w-1-x,b=s.h-1-y;
            unsigned u[]={0,x,a,a,x,y,b,b,y},v[]={0,y,y,b,b,x,x,a,a};
            check(!std::memcmp(image.pixels.data()+4*(v[o]*image.width+u[o]),
                               base.pixels.data()+4*(y*s.w+x),4),"oriented pixels");
        }
    }
}
void edges(){
    raw::Sensor s;
    s.w=s.right=s.width=32;s.h=s.bottom=s.height=24;
    s.black={0};s.white.fill(4095);s.depth=12;s.channels=1;
    s.samples.resize(s.width*s.height);
    s.bayer=s.directional=true;
    for(auto phase:{"0112","2110","1021","1201","110112112110201021112110110112021201"}){
        s.xtrans=std::strlen(phase)==36;
        for(unsigned i=0;phase[i];++i)(s.xtrans?s.mosaic6[i]:s.pattern[i])=phase[i]-'0';
        for(unsigned y=0;y<24;++y)for(unsigned x=0;x<32;++x)s.samples[y*32+x]=x<16?256:3072;
        s.x=s.y=0;s.w=32;s.h=24;s.orientation=1;
        auto image=raw::render(s);
        for(unsigned y=2;y<22;++y)for(unsigned x=13;x<19;++x){
            const auto* row=image.pixels.data()+4*y*32;
            check(row[4*x+1]==row[4*(x<16?5:25)+1],"green across vertical edge");
        }
        s.x=s.y=1;s.w=29;s.h=21;orientations(s);
    }
    s.x=s.y=0;s.w=32;s.h=24;s.bayer=s.xtrans=false;
    s.stacked_rgb=s.subsampled_rg=true;s.channels=3;
    s.samples.assign(32*24*3,0);
    for(unsigned y=0;y<24;++y)for(unsigned x=0;x<32;++x){
        auto p=s.samples.data()+(y*32+x)*3;
        p[2]=x<16?256:3072;
        if(!((x|y)&1))p[0]=p[1]=p[2];
    }
    s.orientation=1;
    auto image=raw::render(s);
    check(!std::memcmp(image.pixels.data()+14*4,image.pixels.data()+15*4,4),"Quattro edge");
    orientations(s);
    for(bool sparse:{false,true}){
        s.subsampled_rg=sparse;
        s.black={128};
        auto shared=raw::render(s);
        s.black={128,128,128};
        check(raw::render(s).pixels==shared.pixels,"shared stacked black level");
        s.black={128,128};
        rejects([&]{raw::render(s);});
        s.black.clear();
        rejects([&]{raw::render(s);});
    }
}
}
int main(){
    try{pi(false);pi(true);stripes();edges();}
    catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
