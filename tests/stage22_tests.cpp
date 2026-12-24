#include "scene.hpp"
#include "image_decode.hpp"
#include "thumbnail_decode.hpp"
#include "viewer_playback.hpp"
#include "webp_canvas.hpp"
#include <iostream>
#include <stdexcept>
#include <string>
using namespace cpv;
namespace {
using Bytes=std::vector<std::uint8_t>;
void check(bool ok,const char* msg){if(!ok)throw std::runtime_error(msg);}
Bytes bytes(std::string_view s){return {s.begin(),s.end()};}
void motion(){
    Apng a;a.width=a.height=1;a.plays=1;
    ApngFrame f;f.image={1,1,{2,3,4,255}};f.delay_num=1;f.delay_den=60;
    a.frames.assign(60,f);
    ViewerPlayback p(std::move(a));
    std::uint64_t ns=0;
    do{ns+=p.presentation_ns();}while(p.advance());
    check(ns>=999999970&&ns<=1000000030&&p.index()==59,"60 Hz timeline");
    WebpCanvas x(2,1),y(2,1);
    for(unsigned i=0;i<32;++i){
        WebpAnimationFrame w;
        w.no_blend=i&1;w.alpha_hint=i&2;w.dispose_background=i&4;
        w.image={2,1,{0,1,2,0,5,6,7,128}};
        if(i&8){w.x=1;w.image.width=1;w.image.pixels.resize(4);}
        const auto& ref=x.show(w);
        check(ref.pixels==y.show(std::move(w)).pixels,"WebP moved frame");
    }
}
void cgm(){
    Bytes b;
    auto record=[&](unsigned c,unsigned id,Bytes p){
        auto n=unsigned(p.size()),v=(c<<12)|(id<<5)|n;
        b.push_back(std::uint8_t(v>>8));b.push_back(std::uint8_t(v));
        b.insert(b.end(),p.begin(),p.end());if(n&1)b.push_back(0);
    };
    record(0,1,{1,'A'});record(0,3,{1,'B'});record(2,2,{0,1});
    record(2,6,{0,0,0,0,0,40,0,32});record(0,4,{});
    record(5,22,{0,1});record(5,23,{255,0,0});
    record(4,11,{0,4,0,4,0,36,0,28});record(0,5,{});record(0,2,{});
    auto image=decode_image(b);
    check(image.width==40&&image.height==32&&image.pixels[4*(16*40+20)]==0&&
          image.pixels[4*(16*40+20)+2]==255&&image.pixels[0]==255,"CGM rectangle");
    check(decode_thumbnail(b,16).bitmap.width==16,"CGM thumbnail");
    b.resize(b.size()-6);
    try{parse_scene(b);}catch(const std::exception&){return;}
    throw std::runtime_error("Incomplete CGM accepted");
}
void flic(){
    for(unsigned depth:{15u,16u,24u}){
        Bytes b(128);
        auto put=[&](size_t i,unsigned n){b.at(i)=std::uint8_t(n);b.at(i+1)=std::uint8_t(n>>8);};
        put(4,0xaf12);put(6,2);put(8,2);put(10,1);put(12,depth);put(16,40);
        for(unsigned i=0;i<2;++i){
            auto start=b.size();b.resize(start+22);
            put(start+4,0xf1fa);put(start+6,1);put(start+20,i?25:26);
            if(i)b.insert(b.end(),{0,2});
            for(unsigned n=0;n<(i?1u:2u);++n){
                if(depth==24){b.push_back(i?255:0);b.push_back(0);b.push_back(i?0:255);}
                else {b.push_back(i?31:0);b.push_back(i?0:depth==15?124:248);}
            }
            put(start,unsigned(b.size()-start));put(start+16,unsigned(b.size()-start-16));
        }
        put(0,unsigned(b.size()));
        ScenePlayback p(b);
        check(p.image().pixels[2]==255&&p.advance()&&p.image().pixels[4]==255,"DTA frame");
        check(decode_thumbnail(b,1).bitmap.width==1,"DTA thumbnail");
    }
}
void vectors(){
    auto text=[](const std::string& s){
        return decode_image(bytes("<svg width='64' height='40'><text x='32' y='25' text-anchor='middle'>"+s+"</text></svg>"));
    };
    check(text("AB").pixels==text("&#65;&#x42;").pixels,"Numeric text references");
    auto render=[](std::string layer){
        return decode_image(bytes(R"({"w":32,"h":32,"ip":0,"op":2,"fr":30,"layers":[{"ty":1,"sw":32,"sh":32,"sc":"#ff0000",)"+layer+"}]}"));
    };
    auto m=render(R"("masksProperties":[{"mode":"s","pt":{"k":{"c":true,"v":[[4,4],[28,4],[28,28],[4,28]],"i":[[0,0],[0,0],[0,0],[0,0]],"o":[[0,0],[0,0],[0,0],[0,0]]}}}])");
    check(m.pixels[4*(16*32+16)+3]==0&&m.pixels[4*33+3]==255,"Lottie subtract mask");
    auto fx=render(R"("ef":[{"ty":29,"ef":[{"v":{"k":4}}]}])");
    check(fx.pixels[3]<255&&fx.pixels[4*(16*32+16)+3]==255,"Lottie blur");
}
}
int main()try{
    motion();cgm();flic();vectors();
    std::cout<<"Motion, CGM, packed FLIC and vector composition passed\n";
}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
