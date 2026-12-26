#include "artwork_test_zip.hpp"
#include "image_decode.hpp"
#include "pixel_ops.hpp"
#include "thumbnail_decode.hpp"
#include <iostream>
#include <stdexcept>
using namespace cpv;
namespace {
void expect(bool ok,const char* what){if(!ok)throw std::runtime_error(what);}
void reject(const Bytes& b){
    try{(void)decode_image(b);}catch(const std::exception&){return;}
    throw std::runtime_error("invalid stream accepted");
}
Bytes qoir(unsigned type,Bytes data){
    Bytes b=bytes("QOIR");
    word(b,8);word(b,0);
    add(b,Bytes{1,0,0,2,2,0,0,0});
    add(b,bytes("QPIX"));
    word(b,unsigned(data.size()+4));word(b,0);
    word(b,unsigned(data.size()),3);
    b.push_back(std::uint8_t(type));
    add(b,data);
    add(b,bytes("QEND"));word(b,0);word(b,0);
    return b;
}
void plotTest(const Bytes& b){
    auto im=decode_image(b);
    expect(std::max(im.width,im.height)==2048,"plot resolution");
    for(unsigned size:{32,64,128,256,512}){
        auto thumb=decode_thumbnail(b,size).bitmap;
        expect(std::max(thumb.width,thumb.height)==size,"plot scale");
        expect(std::any_of(thumb.pixels.begin(),thumb.pixels.end(),[](auto p){return p<240;}),"empty drawing");
    }
}
void filterTest(){
    for(unsigned step:{3,4})for(unsigned w=1;w<=129;++w){
        Bytes src(w*step),row(w*step),dst(w*4),ref(w*step),bgra(w*4,255);
        for(unsigned x=0;x<src.size();++x){
            src[x]=std::uint8_t((x*41u+w)*173u);
            ref[x]=std::uint8_t(src[x]+(x>=step?ref[x-step]:0));
            bgra[4*(x/step)+(x%step==3?3:2-x%step)]=ref[x];
        }
#ifdef CPV_ARM64
        pixel_ops::png_sub_bgra(src.data(),row.data(),dst.data(),src.size(),step);
        expect(row==ref && dst==bgra,"PNG Sub carry or tail");
#else
        pixel_ops::sub_filter(src.data(),row.data(),src.size(),step);
        expect(row==ref,"PNG Sub carry or tail");
#endif
    }
}
}
int main()try{
    filterTest();
    const Bytes expected{1,2,3,255,1,2,3,255};
    for(unsigned type=0;type<4;++type){
        auto data=(type&1)?Bytes{0xf7,1,2,3,0}:expected;
        if(type&2)data.insert(data.begin(),std::uint8_t(data.size()*16));
        auto b=qoir(type,data);
        expect(decode_image(b).pixels==expected,"QOIR tile");
        expect(decode_thumbnail(b,256).bitmap.pixels==expected,"QOIR thumbnail");
        b.pop_back();reject(b);
    }
    reject(qoir(2,{0,0,0}));
    auto b=bytes("SFW93A");
    auto photo=jpeg(16,8);
    add(b,photo);
    expect(decode_image(b).pixels==decode_image(photo).pixels,"SFW JPEG");
    reject(bytes("SFW94A"));
    auto fax=bytes("Sfff");fax.resize(20);fax[4]=1;fax[10]=20;
    add(fax,Bytes{254,16,1,0,0,0,8,0});
    fax.resize(38);
    add(fax,Bytes{1,25,217,254,0});
    expect(decode_image(fax).pixels==Bytes(8*2*4,255),"SFF runs and blank line");
    fax.pop_back();reject(fax);
    plotTest(bytes("IN;SP1;PU0,0PD100,100,0,90;PU;"));
    plotTest(bytes("IN\nPU0,0\nPD100,100\nPU\n"));
    plotTest(bytes("0\nSECTION\n2\nENTITIES\n0\nLINE\n10\n0\n20\n0\n11\n5\n21\n2\n0\nENDSEC\n0\nEOF\n"));
    reject(bytes("0\nSECTION\n2\nENTITIES\n0\nENDSEC\n0\nEOF\n"));
    std::cout<<"Native Stage 42 formats and filter checks passed\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
