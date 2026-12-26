#include "stage40_patterns.hpp"
#include "color_precision.hpp"
#include "heif_icc.hpp"
#include "jpeg.hpp"
#include "professional.hpp"
#include "tiff.hpp"
#include <algorithm>
#include <iostream>

namespace {
using namespace patterns;
using namespace cpv;

void rgb(){
    // Reference linear sRGB response for 50% red over a 25% neutral floor.
    constexpr double red[]{1.22494,1.39835,2.03408,1.66049};
    constexpr double green[]{-.042057,0,-.22881,-.12455};
    for(unsigned i=0;i<4;++i){
        auto profile=matrix(i);
        MatrixIcc m;
        read_matrix_icc(m,profile,false);
        check(std::abs(m.columns[0][0]-red[i])<.002&&std::abs(m.columns[0][1]-green[i])<.002,"D50 adaptation");
        HeifColor icc{};icc.profile.size=profile.size();
        Image im{3,1,{64,64,192,17,255,255,255,0,0,0,0,255}};
        heif_icc_to_srgb(im,profile,&icc);
        auto expected=[](double v){return std::lround(255*(1.055*std::pow(std::min(1.,(64+128*v)/255),1/2.4)-.055));};
        check(std::abs(im.pixels[2]-expected(red[i]))<=1&&std::abs(im.pixels[1]-expected(green[i]))<=1,"encoding");
        check(im.pixels[3]==17&&im.pixels[4]==255&&im.pixels[7]==0&&im.pixels[8]==0,"alpha and endpoints");
    }
}
Bytes printer(unsigned kind){
    // Two points per dimension. Independent C, M, Y and black responses.
    Bytes b(144);b[8]=kind==2?4:2;
    set(b,12,0x70727472);set(b,16,0x434d594b);set(b,20,0x4c616220);set(b,36,0x61637370);
    set(b,128,1);set(b,132,0x41324230);set(b,136,144);
    if(kind==2){
        b.resize(144+136);
        set(b,144,0x6d414220);b[152]=4;b[153]=3;
        set(b,156,32);set(b,168,116);set(b,172,68);
        for(unsigned i=0;i<7;++i)set(b,176+12*i,0x63757276);
        set(b,260,0x02020202);b[276]=2;
    }else{
        b.resize(144+48);
        set(b,144,kind?0x6d667432:0x6d667431);b[152]=4;b[153]=3;b[154]=2;
        for(unsigned i=0;i<3;++i)set(b,156+16*i,65536);
        if(kind){put(b,0x00020002);for(unsigned i=0;i<4;++i)put(b,65535);}
        else for(unsigned i=0;i<1024;++i)b.push_back(std::uint8_t(i));
    }
    for(unsigned i=0;i<16;++i){
        for(unsigned v:{i&1?0u:i&8?100u:255u,i&4?178u:128u,i&2?190u:128u})
            put(b,v*(kind==2?257:kind?256:1),kind?2:1);
    }
    if(kind==1)for(unsigned i=0;i<3;++i)put(b,65535);
    if(!kind)for(unsigned i=0;i<768;++i)b.push_back(std::uint8_t(i));
    set(b,0,unsigned(b.size()));set(b,140,unsigned(b.size()-144));
    return b;
}
Bytes fourJpeg(const Bytes& profile,int adobe){
    Bytes b{255,216},icc;
    append(icc,"ICC_PROFILE");icc.insert(icc.end(),{0,1,1});
    icc.insert(icc.end(),profile.begin(),profile.end());marker(b,226,icc);
    if(adobe>=0)marker(b,238,{'A','d','o','b','e',0,100,0,0,0,0,std::uint8_t(adobe)});
    Bytes q(65,1);q[0]=0;marker(b,219,q);
    marker(b,192,{8,0,8,0,8,4,'C',17,0,'M',17,0,'Y',17,0,'K',17,0});
    Bytes h(36);h[1]=h[19]=1;h[18]=16;marker(b,196,h);
    marker(b,218,{4,'C',0,'M',0,'Y',0,'K',0,0,63,0});
    b.insert(b.end(),{0,255,217});return b;
}
Bytes fourTiff(const Bytes& profile){
    Bytes b{'M','M',0,42,0,0,0,8,0,10};
    auto tag=[&](unsigned id,unsigned type,unsigned n,unsigned v){
        put(b,id,2);put(b,type,2);put(b,n);put(b,v);
    };
    tag(256,4,1,1);tag(257,4,1,1);tag(258,3,4,134);tag(259,3,1,65536);
    tag(262,3,1,5*65536);tag(273,4,1,142);tag(277,3,1,4*65536);
    tag(278,4,1,1);tag(279,4,1,4);tag(34675,7,unsigned(profile.size()),146);
    put(b,0);put(b,0x00080008);put(b,0x00080008);put(b,0x80808080);
    b.insert(b.end(),profile.begin(),profile.end());return b;
}
void inks(){
    for(unsigned kind:{0,1,2}){
        auto profile=printer(kind);
        auto ink=read_cmyk_icc(profile);
        check(bool(ink),"printer profile");
        Bytes paper(4,61);
        ink.store(paper.data(),0,0,0,0);
        check(paper[0]==255&&paper[1]==255&&paper[2]==255&&paper[3]==61,"paper");
        ink.store(paper.data(),0,0,0,.5);
        check(std::abs(int(paper[0])-119)<=1&&paper[2]==paper[1],"black interpolation");
        for(int adobe:{-1,0,2}){
            auto b=fourJpeg(profile,adobe);
            double c=(adobe==0?127:128)/255.,k=(adobe<0?128:127)/255.;
            ink.store(paper.data(),c,c,c,k);paper[3]=255;
            for(unsigned scale:{1,2,4,8}){
                auto im=decode_jpeg_for_display(b,scale).image;
                check(im.width==8/scale&&std::equal(paper.begin(),paper.end(),im.pixels.begin()),"JPEG ink polarity");
            }
        }
        ink.store(paper.data(),128/255.,128/255.,128/255.,128/255.);
        check(decode_tiff(fourTiff(profile)).pixels==paper,"TIFF ink");
        profile.pop_back();
        check(!read_cmyk_icc(profile),"truncated table");
        check(decode_jpeg_for_display(fourJpeg(profile,0)).image.pixels[0]==64,"fallback");
    }
}
void hdr(){
    auto b=gain(32);
    check(hdr_signature(b),"Ultra HDR");
    for(float room:{1.f,2.f,4.f,8.f}){
        std::vector<float> f;
        auto im=decode_hdr(b,{0,1,false,&f,room});
        auto base=std::pow((128/255.+.055)/1.055,2.4);
        double expected=(base+1./64)*std::pow(room,std::pow(128/255.,1/1.8))-1./64;
        check(im.width==32&&f.size()==4096&&std::abs(f[0]-expected)<1e-5&&f.back()==1,"gain exponent");
        check(color::scRGB(f[0])==color::scRGB(f[f.size()-2]),"linear surface");
    }
}
}
int main()try{
    rgb();inks();hdr();
    std::cout<<"Wide gamut, CMYK profiles, JPEG reductions, TIFF, gain and linear output passed\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
