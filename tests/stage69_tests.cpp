#include "animation_buffers.hpp"
#include "animation_rows.hpp"
#include "benchmark_encode.hpp"
#include "heif_icc.hpp"
#include "professional.hpp"
#include "raw.hpp"
#include "stage40_patterns.hpp"
#include "thumbnail_decode.hpp"
#include <algorithm>
#include <iostream>

namespace {
using namespace cpv;
using namespace patterns;
void cameras(){
    raw::Sensor s;
    s.width=s.height=s.w=s.h=s.right=s.bottom=16;
    s.channels=1;s.depth=16;s.white.fill(65535);s.black={0};
    s.bayer=s.directional=s.balance_edges=true;
    s.pattern={0,1,1,2};s.samples.resize(256);
    auto& cam=s.camera;
    cam.analog=cam.neutral={.5,1,.75};
    cam.has_forward=cam.matrix=true;
    // Bradford-adapted linear sRGB colourants in the D50 PCS.
    cam.forward[0]=cam.forward[1]={.436075,.385065,.143060,.222505,.716879,.060616,.013932,.097105,.713863};
    cam.illuminant[0]=2856;cam.illuminant[1]=6504;
    for(unsigned n=0;n<24;++n){
        const double t=(n+1)/26.;
        const double target[]{t,n<6?t:1-t,n<6?t:.08+.11*(n%7)};
        for(unsigned i=0;i<256;++i){
            auto c=s.pattern[(i&1)+2*((i/16)&1)];
            s.samples[i]=std::uint16_t(std::lround(65535*cam.analog[c]*target[c]));
        }
        auto out=raw::render(s);
        check(out.width==16&&out.height==16,"sensor size");
        for(unsigned i=0;i<256;++i)for(unsigned c=0;c<3;++c){
            int code=int(std::lround(255*(1.055*std::pow(target[c],1/2.4)-.055)));
            check(std::abs(int(out.pixels[i*4+2-c])-code)<=1,"D50 colour patch");
        }
    }
    // The only horizontal neighbour at the left edge is bright. Do not
    // count its reflection as independent evidence of a smooth surface.
    cam={};s.samples.assign(256,0);
    s.samples[2*16+1]=65535;
    auto edge=raw::render(s);
    check(edge.pixels[2*16*4+1]==0,"Bayer border gradient");
}

void colour(){
    auto profile=printer(0);
    const auto block=unsigned(profile.size()-144);
    profile.insert(profile.begin()+144,12,0);
    set(profile,128,2);set(profile,136,156);
    set(profile,144,0x41324231);set(profile,148,156+block);set(profile,152,block);
    Bytes second(profile.begin()+156,profile.end());
    for(unsigned i=0;i<16;++i)second[48+1024+3*i]=64;
    profile.insert(profile.end(),second.begin(),second.end());
    set(profile,0,unsigned(profile.size()));
    unsigned last=0;
    for(unsigned intent:{0,1,2,3}){
        set(profile,64,intent);
        auto transform=read_cmyk_icc(profile);
        check(bool(transform),"CMYK profile");
        std::uint8_t p[4]{0,0,0,79};
        transform.store(p,0,0,0,0);
        check(p[3]==79&&((intent&1)?p[0]<100:p[0]>240),"CMYK rendering intent");
        if(intent)check(p[0]!=last,"ICC fallback");
        last=p[0];
    }
    std::vector<float> straight,associated;
    decode_hdr(xtOpacity(1),{0,1,false,&straight});
    auto image=decode_hdr(xtOpacity(2),{0,1,false,&associated});
    check(straight.size()==256&&associated.size()==256&&image.pixels[3]==128,"XT opacity");
    for(unsigned i=0;i<256;i+=4){
        check(associated[i+3]==straight[i+3],"XT unchanged alpha");
        for(unsigned j=0;j<3;++j)
            check(std::abs(associated[i+j]*associated[i+3]-straight[i+j])<1e-6,"XT linear unassociation");
    }
    check(!hdr_signature(xtOpacity(2,true)),"XT fragment");
}

void recycle(){
    using mac::AnimationBuffers;
    AnimationBuffers stream;
    constexpr unsigned w=521,h=139;
    constexpr std::size_t n=w*h*4;
    auto convert=[](const auto* p,auto* q,unsigned count){
        for(unsigned i=0;i<count;++i,p+=4,q+=4){
            for(unsigned k=0;k<3;++k)q[k]=std::uint8_t((p[k]*p[3]+127)/255);
            q[3]=p[3];
        }
    };
    for(unsigned frame=0;frame<17;++frame){
        AnimationRows rows;
        Image blank{w,h,{}};
        Bytes line(4*w,173),reference(n);
        unsigned run=0;
        for(unsigned y=0;y<h;){
            unsigned count=std::min(4+((frame+run*3)%13),h-y);
            line[4*((run*7+frame)%w)+3]=std::uint8_t(frame*19);
            line[4*(w-1)]=std::uint8_t(run);
            check(rows.append_run(line,count,blank),"compact input");
            y+=count;++run;
        }
        rows.render(0,h,reference.data(),convert);
        auto storage=AnimationBuffers::acquire(&stream,n);
        if(frame==8)std::memset(storage->data(),42,n);
        auto p=storage->render(rows,[&](auto* dst,const auto& old){
            check(old.empty()==(!frame||frame==8),"retired layout");
            for(unsigned i=0;i<3;++i)rows.update(i*h/3,(i+1)*h/3,dst,convert,old);
        });
        check(!std::memcmp(p,reference.data(),n),"retired buffer differs");
    }
}

void thumbs(){
    for(unsigned key:{13,14,15}){
        auto data=bench::encode::make(key);
        for(unsigned edge:{96,128,251,256,512,1024}){
            auto a=decode_thumbnail(data,edge);
            ScopedDecodePolicy guard({true,true});
            auto b=decode_thumbnail(data,edge);
            check(a.bitmap.width==b.bitmap.width&&a.bitmap.height==b.bitmap.height&&
                  a.bitmap.has_alpha==b.bitmap.has_alpha&&a.bitmap.pixels==b.bitmap.pixels&&
                  a.info.decoded_width==b.info.decoded_width&&a.info.path==b.info.path,"thumbnail mismatch");
        }
    }
}
}
int main()try{
    cameras();colour();recycle();thumbs();
    std::cout<<"RAW, ICC, JPEG XT, display storage and thumbnail checks passed\n";
}catch(const std::exception& e){
    std::cerr<<e.what()<<'\n';
    return 1;
}
