#include "heif_playback.hpp"
#include "decode_policy.hpp"
#include "jxl_transform.hpp"
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
#include "stage37_fixtures.inc"
void check(bool ok){if(!ok)throw std::runtime_error("Stage 37 reference mismatch");}
void play(std::span<const std::uint8_t> bytes,std::span<const std::uint8_t> y,int cb=128,int cr=128){
    cpv::HeifPlayback player(bytes);
    for(unsigned i=0;i<y.size();i++){
        if(i&&!(i%1024))check(player.advance());
        auto& im=player.image();
        check(player.index()==i/1024&&player.delay_ms()==250&&im.width==32&&im.height==32);
        const double l=(y[i]-16)/219.,u=(cb-128)/224.,v=(cr-128)/224.;
        auto code=[](double t){return int(std::round(t*255));};
        const int rgb[]={code(l+1.772*u),code(l-(.114*1.772*u+.299*1.402*v)/.587),code(l+1.402*v),255};
        for(unsigned c=0;c<4;c++)check(im.pixels[4*(i%1024)+c]==rgb[c]);
    }
}
void reference(){
    using namespace cpv::jxl;
    cpv::JxlInfo info;
    Frame f;
    std::array<Reference,4> refs;
    f.w=f.h=f.outputW=f.outputH=8;f.gab=false;f.epf=0;f.slot=2;f.sources=&refs;
    f.reference=f.encoded=true;
    Grid grid(64,Pixel{.021f,.35f,-.05f});
    display(grid,f,info,nullptr,{},0,1);
    check(refs[2].nativeXYB);
    f.reference=f.encoded=false;
    auto expected=display(grid,f,info,nullptr,{},0,1);
    Grid target(64);
    Patch patch{2,0,0,8,8,0,0};
    patch.ops[0].mode=1;
    f.copies.push_back(patch);
    check(display(target,f,info,nullptr,{},0,1).pixels==expected.pixels);
}
}
int main()try{
    reference();
    auto full=cpv::decode_jxl(progressive);
    cpv::JxlPlayback display(progressive,false,true);
    check(!display.finished()&&display.image().pixels!=full.pixels);
    check(display.advance()&&display.finished()&&display.image().pixels==full.pixels);
    check(!display.advance());
    for(bool serial:{true,false}){
        cpv::ScopedDecodePolicy scope({serial});
        play(pan32,pan32Y);
        play(scroll32q30,scroll32q30Y);
        play(dc32,dc32Y,120,100);
        play(bdc32,bdc32Y,120,100);
    }
    std::cout<<"HEVC motion, P/B residuals and JPEG XL XYB reference passed\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
