#include "animation_buffers.hpp"
#include "animation_rows.hpp"
#include "benchmark_encode.hpp"
#include "heif_icc.hpp"
#include "professional.hpp"
#include "raw.hpp"
#include "stage40_patterns.hpp"
#include "scene.hpp"
#include "thumbnail_decode.hpp"
#include <algorithm>
#include <iostream>

namespace {
using namespace cpv;
using namespace patterns;
// A short text fragment must not pay the cost of thousands of unrelated
// image resources. A form is free to bind the same font name differently.
void pdf_resources(){
    auto render=[](bool many,bool distinct){
        std::string pdf=R"(%PDF-1.4
1 0 obj <</Type/Catalog/Pages 2 0 R>>endobj
2 0 obj <</Type/Pages/Kids[3 0 R]/Count 1/MediaBox[0 0 90 48]>>endobj
3 0 obj <</Type/Page/Contents 4 0 R/Resources 5 0 R>>endobj
4 0 obj <<>>stream
BT /F 16 Tf 3 Tr [)";
        for(unsigned i=0;i<2400;++i)pdf+="<0041>";
        pdf+=R"(] TJ 0 Tr 1 0 0 1 8 26 Tm <00410041> Tj ET /Child Do
endstream
endobj
5 0 obj <</XObject<</Child 8 0 R)";
        if(many)for(unsigned i=0;i<2400;++i)pdf+="/Picture"+std::to_string(i)+" 8 0 R";
        pdf+=R"(>>/Font<</F 6 0 R>>>>endobj
6 0 obj <</Type/Font/Subtype/Type0/Encoding/Identity-H/ToUnicode 7 0 R>>endobj
7 0 obj <<>>stream
1 beginbfchar <0041> <042F> endbfchar
endstream
endobj
8 0 obj <</Type/XObject/Subtype/Form/BBox[0 0 90 48]/Resources<</Font<</F )";
        pdf+=distinct?"9":"6";
        pdf+=R"( 0 R>>>>>>stream
BT /F 16 Tf 8 5 Td <00410041> Tj ET
endstream
endobj
9 0 obj <</Type/Font/Subtype/Type0/Encoding/Identity-H/ToUnicode 10 0 R>>endobj
10 0 obj <<>>stream
1 beginbfchar <0041> <004C> endbfchar
endstream
endobj
%%EOF)";
        Bytes data(pdf.begin(),pdf.end());
        auto doc=parse_scene(data);
        std::shared_ptr<SvgPage> page;
        return doc.prepare(0,0,&page).pixels;
    };
    auto reference=render(false,true);
    check(reference==render(true,true),"shared resource dictionary changed text");
    check(reference!=render(false,false),"nested PDF font binding");
}
void pdf_type3(){
    Bytes b;
    append(b,R"(%PDF-1.4
1 0 obj <</Type/Catalog/Pages 2 0 R>>endobj
2 0 obj <</Type/Pages/Kids[3 0 R]/Count 1/MediaBox[0 0 60 40]>>endobj
3 0 obj <</Type/Page/Contents 4 0 R/Resources<</Font<</F 5 0 R>>>>>>endobj
4 0 obj <<>>stream
0 1 0 rg BT /F 20 Tf 8 10 Td (!!) Tj ET
endstream
endobj
5 0 obj <</Type/Font/Subtype/Type3/FontMatrix[.002 0 0 .002 0 0]
/FontBBox[0 0 300 300]/FirstChar 33/LastChar 33/Widths[500]
/Encoding<</Differences[33 /mark]>>/CharProcs<</mark 6 0 R>>>>endobj
6 0 obj <<>>stream
500 0 0 0 300 300 d1 0 0 300 300 re f
endstream
endobj
%%EOF)");
    auto scene=parse_scene(b);
    auto im=scene.draw(0,0);
    auto green=[&](unsigned x){
        auto i=4*(im.width*48+x);
        return !im.pixels.at(i) && im.pixels.at(i+1)==255 && !im.pixels.at(i+2);
    };
    check(im.width==120 && green(20) && !green(48) && green(60),"Type 3 vector marks");
}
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
    cameras();colour();recycle();thumbs();pdf_resources();pdf_type3();
    std::cout<<"RAW, ICC, JPEG XT, display storage, thumbnails and PDF checks passed\n";
}catch(const std::exception& e){
    std::cerr<<e.what()<<'\n';
    return 1;
}
