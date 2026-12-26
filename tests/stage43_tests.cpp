#include "artwork_test_zip.hpp"
#include "av1_inverse_transform.hpp"
#include "av1_coeff_scan.hpp"
#include "av1_raster_prediction.hpp"
#include "decode_policy.hpp"
#include "deflate.hpp"
#include "image_decode.hpp"
#include "scene.hpp"
#include "scientific.hpp"
#include "thumbnail_decode.hpp"
#include <bit>
#include <iostream>
#include <stdexcept>
using namespace cpv;
namespace {
void expect(bool ok,const char* label){if(!ok)throw std::runtime_error(label);}
template<class Fn> void rejects(Fn fn){
    try{fn();}catch(const std::runtime_error&){return;}
    throw std::runtime_error("invalid data accepted");
}
void verify(const Bytes& b,const Bytes& pixels){
    expect(decode_image(b).pixels==pixels,"viewer pixels");
    for(unsigned e:{96,128,256,512,1024})
        expect(decode_thumbnail(b,e).bitmap.pixels==pixels,"thumbnail pixels");
}
Bytes xisf(const std::string& images){
    auto xml=bytes("<xisf version='1.0'>"+images+"</xisf>");
    auto b=bytes("XISF0100");word(b,unsigned(xml.size()));word(b,0);add(b,xml);return b;
}
const Bytes bw={0,0,0,255,255,255,255,255};
void astronomy(){
    auto image=std::string("<Image geometry='2:1:1' sampleFormat='UInt16' ");
    auto b=xisf(image+"location='inline:hex'>0000ffff</Image>"
                "<Image geometry='1:1:4' colorSpace='RGB' sampleFormat='UInt8' location='inline:base64'>"
                "/wAAQA==</Image>");
    verify(b,bw);
    auto s=parse_scene(b);
    expect(s.pages==2&&s.draw(1,0).pixels==Bytes{0,0,255,64},"XISF image index");
    verify(xisf(image+"location='embedded'><Data encoding='base64'>AAD//w==</Data></Image>"),bw);
    auto cube=xisf("<Image geometry='2:1:2:1' sampleFormat='UInt8' location='inline:hex'>00ffff00</Image>");
    auto sequence=parse_scene(cube);
    expect(sequence.pages==2&&sequence.draw(1,0).pixels[0]==255,"XISF cube");
    auto compressed=deflate::encode_zlib(Bytes{0,255,0,255});
    auto payload=std::to_string(compressed.size());
    b=xisf(image+"location='attachment:512:"+payload+"' compression='zlib+sh:4:2' subblocks='"+payload+",4'/>");
    b.resize(512);add(b,compressed);
    verify(b,bw);
    b.pop_back();rejects([&]{decode_image(b);});
    rejects([&]{decode_image(xisf(image+"location='attachment:0:4'/>"));});
    rejects([&]{decode_image(xisf(image+"location='url:https://invalid'/>"));});
    rejects([&]{decode_image(xisf(image+"location='inline:hex'>0000ffzz</Image>"));});
    // Simulate a large master with a single embedded thumbnail. Indexing
    // and the shell must not try to read the large attachment.
    auto prefix=xisf("<Image geometry='9576:6388:1' sampleFormat='UInt16' location='attachment:4096:122342976'>"
                     "<Thumbnail geometry='2:1:1' sampleFormat='UInt8' location='attachment:1024:2'/>"
                     "</Image>");
    prefix.resize(4096);prefix[1025]=255;
    TiffInput input{122342976+4096,&prefix,[](void* ctx,std::uint64_t pos,std::span<std::uint8_t> out){
        auto& src=*static_cast<Bytes*>(ctx);
        expect(pos<=src.size()&&out.size()<=src.size()-pos,"large attachment overread");
        std::copy_n(src.data()+pos,out.size(),out.begin());
    }};
    auto preview=science::parse(input);
    expect(preview.preview&&preview.info.width==9576&&preview.poster(256).pixels==bw,"XISF preview");
    expect(preview.info.height==6388,"XISF master size");
    auto raw=xisf("<Image geometry='117:103:1' sampleFormat='UInt16' byteOrder='big' location='attachment:512:24102'/>");
    std::fill_n(raw.begin()+12,4,'0');
    raw.resize(512);
    for(unsigned i=0;i<117*103;++i)word(raw,i*3137u,2);
    input.length=raw.size();input.context=&raw;
    bool flat=false;
    auto streamed=science::parse(input,&flat);
    auto memory=parse_scene(raw);
    for(unsigned e:{1,17,52,96,116})
        expect(flat&&streamed.poster(e).pixels==memory.poster(e).pixels,"XISF raw strip rounding");
    Bytes fits;
    auto unit=[&](std::initializer_list<const char*> cards){
        for(auto card:cards){auto at=fits.size();add(fits,bytes(card));fits.resize(at+80,32);}
        fits.resize((fits.size()+2879)/2880*2880,32);
    };
    unit({"SIMPLE  = T","BITPIX  = 8","NAXIS   = 3","NAXIS1  = 2","NAXIS2  = 1",
          "NAXIS3  = 3","CTYPE3  = 'FREQ'","END"});
    add(fits,{1,2,2,1,3,5});
    s=parse_scene(fits);
    expect(s.pages==3&&s.draw(2,0).pixels==bw&&s.draw(1,0).pixels[0]==255,"spectral planes");
    fits.clear();
    unit({"SIMPLE  = T","BITPIX  = 8","NAXIS   = 0","END"});
    unit({"XTENSION= 'BINTABLE'","BITPIX  = 8","NAXIS   = 2","NAXIS1  = 8","NAXIS2  = 2",
          "PCOUNT  = 8","GCOUNT  = 1","TTYPE1  = 'COMPRESSED_DATA'","TFORM1  = '1PB'",
          "ZIMAGE  = T","ZBITPIX = 16","ZNAXIS  = 3","ZNAXIS1 = 2","ZNAXIS2 = 1","ZNAXIS3 = 2",
          "ZCMPTYPE= 'RICE_1'","ZVAL2   = 2","END"});
    for(auto i:{0u,4u}){be(fits,4);be(fits,i);}
    add(fits,{0,2,0x18,4,0,8,0x18,4});
    s=parse_scene(fits);
    expect(s.pages==2&&s.draw(1,0).pixels==bw,"FITS Rice cube");
    fits.resize(fits.size()-1);rejects([&]{parse_scene(fits).draw(1,0);});
}
Bytes jls(unsigned n,unsigned depth){
    Bytes b{255,216};
    Bytes frame{std::uint8_t(depth),0,1,0,2,std::uint8_t(n)};
    for(unsigned c=1;c<=n;++c)add(frame,{std::uint8_t(c),17,0});
    marker(b,247,frame);
    for(unsigned c=1;c<=n;++c){
        marker(b,218,Bytes{1,std::uint8_t(c),0,0,0,0});
        b.push_back(192);
    }
    add(b,{255,217});
    return b;
}
void medical(){
    Bytes nii(352);
    le(nii,0,348);nii[40]=5;nii[42]=1;nii[44]=1;nii[46]=2;nii[48]=1;nii[50]=3;
    le(nii,68,2003,2);nii[70]=2;nii[72]=8;
    le(nii,108,std::bit_cast<unsigned>(352.f));le(nii,344,0x00312b6e);
    add(nii,{255,0,0,255,0,0});
    auto stack=parse_scene(nii);
    expect(stack.pages==2&&stack.draw(0,0).pixels==Bytes{0,0,255,255}&&
           stack.draw(1,0).pixels==Bytes{0,255,0,255},"NIfTI channel stride");
    Bytes czi=bytes("ZISRAWFILE");czi.resize(32);
    add(czi,bytes("ZISRAWSUBBLOCK"));czi.resize(320);
    le(czi,48,304);le(czi,56,304);le(czi,72,48);
    czi[80]='D';czi[81]='V';czi[82]=11;czi[108]=2;
    czi[112]='X';czi[120]=2;czi[132]='Y';czi[140]=1;
    for(float v:{3.f,4.f,0.f,0.f,0.f,0.f,0.f,0.f,0.f,0.f,5.f,0.f})word(czi,std::bit_cast<unsigned>(v));
    verify(czi,{255,0,0,255,0,0,255,255});
    verify(jls(2,8),Bytes(8));
    Bytes sampled{255,216};
    marker(sampled,247,Bytes{8,0,2,0,2,3,1,34,0,2,33,0,3,17,0});
    marker(sampled,218,Bytes{3,1,0,2,0,3,0,0,1,0});
    add(sampled,{254,255,217});
    verify(sampled,{0,0,0,255,0,0,0,255,0,0,0,255,0,0,0,255});
    Bytes dicom(128);add(dicom,bytes("DICM"));
    auto tag=[&](unsigned g,unsigned t){word(dicom,g,2);word(dicom,t,2);};
    auto element=[&](unsigned t,const Bytes& data){
        tag(t==16+0x10000?0x7fe0:40,t);word(dicom,unsigned(data.size()));add(dicom,data);
    };
    element(2,{3,0});element(4,bytes("YBR_PARTIAL_422 "));element(16,{1,0});element(17,{2,0});
    element(256,{8,0});element(0x10010,{16,235,128,128});
    verify(dicom,bw);
    dicom.resize(132);
    auto vr=[&](unsigned g,unsigned t,const char* type,Bytes data){
        tag(g,t);add(dicom,bytes(type));if(data.size()%2)data.push_back(0);
        word(dicom,unsigned(data.size()),2);add(dicom,data);
    };
    vr(2,16,"UI",bytes("1.2.840.10008.1.2.4.80"));
    vr(40,4,"CS",bytes("MONOCHROME1 "));vr(40,16,"US",{1,0});vr(40,17,"US",{2,0});
    vr(40,256,"US",{16,0});vr(40,257,"US",{12,0});vr(40,259,"US",{1,0});
    vr(40,0x1050,"DS",bytes("0 "));vr(40,0x1051,"DS",bytes("3 "));
    tag(0x7fe0,16);add(dicom,{'O','B',0,0});word(dicom,0xffffffff);
    tag(65534,0xe000);word(dicom,0);
    auto data=jls(1,12);if(data.size()%2)data.push_back(0);
    tag(65534,0xe000);word(dicom,unsigned(data.size()));add(dicom,data);
    tag(65534,0xe0dd);word(dicom,0);
    verify(dicom,{64,64,64,255,64,64,64,255});
}
void textures(){
    auto dds=bytes("DDS ");dds.resize(148);
    le(dds,4,124);dds[12]=1;dds[16]=2;dds[76]=32;dds[80]=4;
    le(dds,84,0x30315844);dds[128]=51;dds[132]=3;dds[140]=1;
    add(dds,{128,127,0,129});
    verify(dds,{0,255,0,255,0,0,128,255});
    Bytes ktx{171,75,84,88,32,50,48,187,13,10,26,10};
    ktx.resize(120);le(ktx,12,1000288000);ktx[16]=1;ktx[20]=2;ktx[24]=1;ktx[28]=4;
    ktx[36]=ktx[40]=1;ktx[48]=104;ktx[52]=16;ktx[80]=120;ktx[88]=ktx[96]=32;
    Bytes block{252,253,255,255,255,255,255,255,255,255,0,0,0,0,255,255};
    add(ktx,block);add(ktx,Bytes(block));ktx[ktx.size()-7]=0;
    auto volume=parse_scene(ktx);
    expect(volume.pages==4&&volume.draw(2,0).pixels[2]==255&&volume.draw(3,0).pixels[2]==0,"KTX2 ASTC 3D");
    ktx.pop_back();rejects([&]{parse_scene(ktx).draw(3,0);});
    Bytes basis(77+23*3);basis[0]='s';basis[1]='B';basis[4]=77;basis[14]=3;basis[20]=19;basis[65]=77;
    for(unsigned i=0;i<3;i++){
        unsigned at=77+23*i;
        basis[at]=i==2?1:0;basis[at+3]=i==1?1:0;basis[at+5]=i==0?4:i==1?2:3;
        basis[at+7]=basis[at+9]=basis[at+11]=1;
        le(basis,at+13,unsigned(basis.size()));basis[at+17]=16;add(basis,block);
    }
    le(basis,8,unsigned(basis.size()-77));
    auto pages=parse_scene(basis);
    expect(pages.pages==3&&pages.draw(1,0).width==2&&pages.draw(2,0).width==3,"Basis physical pages");
}
void streamedPng(){
    // Exercise the Apple producer/consumer path with fractional row edges,
    // transparent pixels and a source width that is not a NEON multiple.
    constexpr unsigned w=2053,h=1027;
    Bytes b{137,80,78,71,13,10,26,10},header,scan;
    be(header,w);be(header,h);add(header,{8,6,0,0,0});
    chunk(b,"IHDR",header);
    for(unsigned y=0;y<h;++y){
        scan.push_back(0);
        for(unsigned x=0;x<w;++x){
            scan.push_back(std::uint8_t(x));scan.push_back(std::uint8_t(y));
            scan.push_back(std::uint8_t(x+y));scan.push_back(std::uint8_t(x^y));
        }
    }
    chunk(b,"IDAT",deflate::encode_zlib(scan,4,deflate::BlockMode::stored));
    chunk(b,"IEND",{});
    for(unsigned edge:{32,251,789}){
        auto result=decode_thumbnail(b,edge).bitmap;
        auto policy=decode_policy;policy.scalar=true;policy.serial=true;
        ScopedDecodePolicy scope(policy);
        auto reference=decode_thumbnail(b,edge).bitmap;
        expect(reference.pixels==result.pixels&&reference.has_alpha&&result.has_alpha,"PNG streaming parity");
    }
}
void transforms(){
    for(unsigned d:{8,10,12}){
        std::array<std::uint16_t,24*24> samples;
        std::array<std::uint8_t,36> ready;
        ready.fill(1);
        for(unsigned i=0;i<samples.size();++i)samples[i]=std::uint16_t((i*617u)&((1u<<d)-1));
        Av1PredictionPlane plane{samples,24,24,24,ready,0,0,24,24,{}};
        for(unsigned x:{0,4,20})for(unsigned y:{0,4,20}){
            std::array<std::uint16_t,128> a,b;
            auto predict=[&](auto& out){return av1_predict_raster_intra(
                plane,d,x,y,16,8,0,0,true,true,false,false,out);};
            const auto fast=predict(a);
            auto policy=decode_policy;policy.scalar=true;
            ScopedDecodePolicy scope(policy);
            const auto ref=predict(b);
            expect(a==b&&fast.mode==ref.mode&&fast.angle==ref.angle,"AV1 DC edge prediction");
        }
    }
    for(unsigned d:{8,10,12})for(unsigned i=0;i<19;++i){
        auto g=av1_coeff_geometry(i);
        unsigned w=g.width,h=g.height,side=std::max(w,h);
        for(int v:{-(1<<(7+d)),-12345,-1,1,753,(1<<(7+d))-1}){
            std::vector<int> c(g.count),r(w*h);
            c[0]=v;
            auto delta=av1_inverse_dc(d,w,h,v);
            auto policy=decode_policy;policy.scalar=true;ScopedDecodePolicy scope(policy);
            if(side==4){auto p=av1_inverse_transform4(d,i,0,false,c);r.assign(p.begin(),p.end());}
            if(side==8)av1_inverse_transform8(d,i,0,c,r);
            if(side==16)av1_inverse_transform16(d,i,0,c,r);
            if(side==32)av1_inverse_transform32(d,i,0,c,r);
            if(side==64)av1_inverse_transform64(d,i,0,c,r);
            expect(std::all_of(r.begin(),r.end(),[&](int x){return x==delta;}),"AV1 DC rounding");
        }
    }
}
}
int main()try{
    astronomy();medical();textures();transforms();streamedPng();
    std::cout<<"Stage 43 native tests passed\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
