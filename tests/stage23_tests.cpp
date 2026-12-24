#include "layers.hpp"
#include "thumbnail_decode.hpp"
#include "gif.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
using Bytes = std::vector<std::uint8_t>;
void check(bool condition) {
    if (!condition) throw std::runtime_error("stage 23 mismatch");
}
template <typename F> void rejects(F f) {
    try { f(); } catch (const std::runtime_error&) { return; }
    throw std::runtime_error("bad input accepted");
}
void little(Bytes& b, unsigned pos, unsigned value, unsigned count=4) {
    for(unsigned i=0;i<count;++i)b.at(pos+i)=std::uint8_t(value>>(8*i));
}
void label(Bytes& b,unsigned pos,std::string_view text) {
    std::copy(text.begin(),text.end(),b.begin()+pos);
}
void blends() {
    using namespace cpv::layers;
    Canvas canvas(1,1,0);
    cpv::Image black{1,1,{0,0,0,255}},light{1,1,{255,255,255,1}};
    canvas.place(black,0,0);
    for(int i=0;i<256;++i)canvas.place(light,0,0);
    const auto ref=255*(1-std::pow(254./255.,256));
    check(canvas.image.pixels[0]==std::lround(ref));
    double values[4];
    canvas.read(0,values);
    check(std::abs(values[0]-ref)<.1);
    canvas.place(black,0,0);
    canvas.read(0,values);
    check(values[0]==0 && values[3]==255);
    double precise[]{.4,.4,.4,255};
    canvas.paint(canvas.at(0,0),black.pixels.data(),255,Blend::normal,precise);
    canvas.read(0,values);
    check(std::abs(values[1]-.4)<.003);
}
void film() {
    Bytes b(1664+3*8);
    label(b,0,"XPDS");
    little(b,4,1664);little(b,770,3,2);little(b,772,2);little(b,776,1);
    for(unsigned c=0;c<3;++c){
        unsigned pos=800+72*c;
        b[pos]=std::uint8_t(c+1);b[pos+1]=2;b[pos+3]=32;
        little(b,pos+8,1664+c*8);
        little(b,1664+c*8,std::bit_cast<unsigned>(float(c+1)));
        little(b,1668+c*8,std::bit_cast<unsigned>(.125f*(c+1)));
    }
    std::vector<float> linear;
    auto image=cpv::decode_hdr(b,{0,1,false,&linear});
    check(image.width==2 && linear==std::vector<float>({1,2,3,1,.125f,.25f,.375f,1}));
    check(cpv::decode_thumbnail(b,256).bitmap.width==2);
    b.pop_back();
    rejects([&]{cpv::decode_hdr(b,{});});
}
void sai() {
    Bytes b(80+146,1);
    std::fill_n(b.begin(),80,0);
    label(b,0,"SAI-CANVAS-TYPE0");little(b,20,1024);little(b,24,1024);
    little(b,32,1);label(b,64,"thum");little(b,72,80);
    little(b,80,8);little(b,84,8);label(b,88,"jssf");
    little(b,92,8,2);little(b,94,8,2);little(b,96,3,2);
    // One neutral 4:4:4 MCU. Zero differences and EOB in each channel.
    b.insert(b.end(),{2,0,0x28,0x03});
    auto scene=cpv::parse_scene(b);
    check(scene.preview && scene.info.format=="SAI2");
    auto im=scene.poster(0);
    check(im.width==8 && im.height==8 && im.pixels[0]==128);
    check(cpv::decode_thumbnail(b,256).bitmap.pixels==im.pixels);
    b.pop_back();
    rejects([&]{cpv::parse_scene(b);});
}
void gifPrefix() {
    Bytes b{'G','I','F','8','9','a',1,0,1,0,128,0,0,0,0,0,255,255,255};
    Bytes frame{44,0,0,0,0,1,0,1,0,0,2,2,68,1,0};
    b.insert(b.end(),frame.begin(),frame.end());
    frame[12]=0xff;
    b.insert(b.end(),frame.begin(),frame.end());b.push_back(59);
    rejects([&]{cpv::decode_gif(b);});
    bool partial=false;
    auto recovered=cpv::decode_gif_for_display(b,partial);
    check(partial && recovered.frames.size()==1 && recovered.frames[0].image.pixels.size()==4);
}
}
int main() try {
    blends(); film(); sai(); gifPrefix();
    std::cout<<"Layer precision, planar DPX, SAI2 and animation recovery passed\n";
} catch (const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
