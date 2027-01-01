#include "artwork_test_zip.hpp"
#include "decode_policy.hpp"
#include "dng.hpp"
#include "image_decode.hpp"
#include "layers.hpp"
#include "raw.hpp"
#include "thumbnail_decode.hpp"
#include "webp_playback.hpp"
#include <bit>
#include <iostream>
#include <source_location>
#include <stdexcept>

namespace {
using namespace cpv;
void check(bool ok,std::source_location loc=std::source_location::current()){
    if(!ok)throw std::runtime_error("Stage 82 check at line "+std::to_string(loc.line()));
}
template<class F> void reject(F f){
    try{f();}catch(const std::runtime_error&){return;}
    check(false);
}
Bytes camera(bool corrected,unsigned invalid=0){
    // An independent reference has all four row/column operations baked
    // into its linear sensor values. Only every other site is selected.
    constexpr unsigned w=48,h=32,fields=13,offset=14+fields*12;
    Bytes ops;
    be(ops,corrected?4:0);
    if(corrected)for(unsigned k=10;k<=13;++k){
        auto count=(k&1?w:h)/2;
        be(ops,k);be(ops,0x01030000);be(ops,0);be(ops,36+4*count);
        be(ops,0);be(ops,1);be(ops,h);be(ops,w);be(ops,0);be(ops,1);
        be(ops,invalid==1?0:2);be(ops,2);be(ops,count+(invalid==2));
        for(unsigned i=0;i<count;++i){
            float v=k<12?(i%2?.2f:0.f):(i%3?1.f:2.f);
            be(ops,invalid==3?0x7fc00000u:std::bit_cast<unsigned>(v));
        }
    }
    Bytes b;
    auto field=[&](unsigned id,unsigned value,unsigned type=4,unsigned n=1){
        word(b,id,2);word(b,type,2);word(b,n);word(b,value);
    };
    word(b,0x2a4949);word(b,8);word(b,fields,2);
    field(256,w);field(257,h);field(258,16,3);field(259,1,3);field(262,32803,3);
    field(273,offset+unsigned(ops.size()));field(277,1,3);field(278,h);field(279,w*h*2);
    field(33421,0x20002,3,2);field(33422,0x02010100,1,4);field(50706,0x401,1,4);
    field(51009,corrected?offset:0,7,unsigned(ops.size()));word(b,0);
    check(b.size()==offset);add(b,ops);
    for(unsigned y=0;y<h;++y)for(unsigned x=0;x<w;++x){
        unsigned raw=8000;
        if(!corrected&&!(y&1)&&(x&1)){
            raw+=13107*((y/2)%2+(x/2)%2);
            if(!((y/2)%3))raw*=2;
            if(!((x/2)%3))raw*=2;
        }
        word(b,std::min(65535u,raw),2);
    }
    return b;
}
void rawCases(){
    auto a=camera(true),b=camera(false);
    check(raw::unpack_dng(a).axis.size()==4);
    check(decode_dng(a).pixels==decode_dng(b).pixels);
    check(decode_thumbnail(a,12).bitmap.pixels==decode_thumbnail(b,12).bitmap.pixels);
    for(unsigned i=1;i<=3;++i)reject([&]{raw::unpack_dng(camera(true,i));});
}
Bytes sketch(std::string layers){
    return zip({{"document.json",bytes(R"({"pages":[{"_ref":"pages/p"}]})")},
        {"meta.json",bytes("{}")},{"pages/p.json",bytes("{\"_class\":\"page\",\"layers\":["+layers+"]}")}});
}
void design(){
    auto art=sketch(R"({"_class":"rectangle","frame":{"width":3,"height":1},"style":{"fills":[{"fillType":1,
        "gradient":{"from":"{0, 0}","to":"{1, 0}","stops":[{"position":0,"color":{"red":1}},
        {"position":0.5,"color":{"green":1}},{"position":1,"color":{"blue":1}}]}}]}})");
    check(decode_image(art).pixels==Bytes{0,85,170,255,0,255,0,255,170,85,0,255});
    ScenePlayback p(art);
    check(!p.preview()&&!p.saved_composite());
    auto label=sketch(R"({"_class":"text","frame":{"width":48,"height":20},
        "attributedString":{"string":"ABC","attributes":[{"location":0,"length":3,"attributes":{
        "MSAttributedStringFontAttribute":{"attributes":{"size":16}},
        "MSAttributedStringColorAttribute":{"red":1}}}]}})");
    auto t=decode_image(label);
    check(t.width==48&&std::any_of(t.pixels.begin(),t.pixels.end(),[](auto b){return b!=0;}));
    // The shell bitmap is premultiplied. All visible ink here is pure red.
    for(std::size_t i=0;i<t.pixels.size();i+=4)t.pixels[i+2]=t.pixels[i+3];
    for(auto edge:{96,128,256,512,1024})
        check(decode_thumbnail(label,edge).bitmap.pixels==t.pixels);
    layers::Canvas target(1,1,0);
    std::uint8_t color[]{10,20,255,255},mask[]{0,0,0,128};
    auto d=target.image.pixels.data();
    target.paint(d,color,255,layers::Blend::normal);
    target.paint(d,mask,255,layers::Blend::erase);
    check(d[3]==127&&d[2]==255);
}
WebpAnimation stream(){
    // The same 2x2 VP8L rectangle as webp_animation_tests, with varying
    // blend, delay, disposal and offsets across a finite loop boundary.
    auto data=std::make_shared<const Bytes>(Bytes{0x2f,1,0x40,0,0x10,7,0x50,0x8a,0x7a,0x54,0xa1,0x80,0x81,0x88,0xe8,0x7f,0});
    WebpAnimation a{4,4,{},2,{}};
    a.source=data;
    for(unsigned i=0;i<7;++i){
        WebpFrame f{2*(i%2),2*((i/2)%2),2,2,11+i,bool(i&1),bool(i&2),true,WebpCodec::vp8l,{0,data->size()}};
        a.ranges.push_back(f);
        a.frames.push_back({{},f.x,f.y,f.duration_ms,f.dispose_background,f.no_blend,f.codec,true});
    }
    return a;
}
void timeline(){
    auto eager=stream();
    for(unsigned i=0;i<7;++i)eager.frames[i].image=decode_webp_frame(*eager.source,eager.ranges[i]);
    eager.ranges.clear();
    WebpPlayback reference(std::move(eager)),first(stream());
    WebpPlayback moved(std::move(first));
    for(unsigned i=0;i<14;++i){
        check(moved.image().pixels==reference.image().pixels&&moved.delay_ms()==reference.delay_ms());
        check(moved.advance()==reference.advance());
    }
    check(moved.finished()&&moved.completed_plays()==2);
    auto broken=stream();
    broken.ranges[3].image.size=1;
    WebpPlayback prefix(std::move(broken));
    check(prefix.advance()&&prefix.advance());
    reject([&]{prefix.advance();});
}
}
int main()try{
    design();rawCases();timeline();
    ScopedDecodePolicy serial({true,true});
    timeline();rawCases();
    std::cout<<"Stage 82 layers, sensor corrections and WebP playback passed\n";
    return 0;
}catch(const std::exception& e){
    std::cerr<<e.what()<<'\n';
    return 1;
}
