// Synthetic frame checks for both releases. Keep the oracle independent of the
// animation cache by redrawing each frame in scalar mode.
#include "decode_policy.hpp"
#include "scene.hpp"
#include "thumbnail_decode.hpp"
#include <algorithm>
#include <iostream>
#include <source_location>
#include <stdexcept>
#include <string>
#include <string_view>

namespace {
using namespace cpv;
using B=std::vector<std::uint8_t>;
void check(bool b,std::source_location l=std::source_location::current()){
    if(!b)throw std::runtime_error("Motion check failed at "+std::to_string(l.line()));
}
void controls(std::string_view name,std::string_view source,unsigned frames,unsigned interval){
    B data(source.begin(),source.end());
    if(name=="smil"){
        // Store SVG in a single uncompressed DEFLATE block for the SVGZ player.
        auto n=unsigned(data.size()),crc=scene::crc(data);
        B z{31,139,8,0,0,0,0,0,0,255,1};
        for(auto v:{n,~n}){
            z.push_back(std::uint8_t(v));z.push_back(std::uint8_t(v>>8));
        }
        z.insert(z.end(),data.begin(),data.end());
        for(auto v:{crc,n})for(unsigned i=0;i<4;++i)z.push_back(std::uint8_t(v>>(8*i)));
        data=std::move(z);
    }
    ScenePlayback playback(data);
    auto scene=parse_scene(data);
    std::uint64_t combined=0,period=0;
    unsigned changes=0;
    Image prior;
    check(playback.image().width==80&&playback.image().height==32);
    for(unsigned i=0;i<frames*2;++i){
        auto& im=playback.image();
        {
            ScopedDecodePolicy scalar({true,true});
            auto drawn=scene.draw(i%frames,0);
            check(im.pixels==drawn.pixels);
        }
        if(i&&prior.pixels!=im.pixels)++changes;
        if(playback.unchanged())check(im.pixels==prior.pixels);
        if(name=="matte"){
            auto red=[&](unsigned x){
                auto j=(10*80+x)*4;
                return im.pixels[j+3]==255&&im.pixels[j+2]>250&&im.pixels[j]<5;
            };
            check(red(10)&&!red(70));
        }
        for(auto value:im.pixels)combined=combined*131+value;
        prior=im;
        if(i<frames)period+=playback.presentation_ns();
        check(playback.advance());
    }
    check(period==std::uint64_t(frames)*interval*1000000);
    if(name!="matte")check(changes>=3);
    for(auto edge:{16,32,96,128,256,512,1024}){
        auto a=decode_thumbnail(data,edge).bitmap;
        ScopedDecodePolicy scalar({true,true});
        check(std::max(a.width,a.height)<=unsigned(edge));
        check(a.pixels==decode_thumbnail(data,edge).bitmap.pixels);
    }
    std::cout<<name<<','<<frames*2<<','<<period<<','<<changes<<','<<combined<<'\n';
}
}
int main()try{
    std::cout<<"scene,frames_checked,period_ns,changes,bgra131\n";
    controls("matte",R"({"v":"5.7","w":80,"h":32,"ip":0,"op":6,"fr":25,"layers":[
        {"ty":1,"td":1,"sw":40,"sh":32,"sc":"#ffffff","ks":{}},
        {"ty":1,"tt":1,"sw":80,"sh":32,"sc":"#0000ff","ks":{},
         "ef":[{"ty":21,"ef":[{},{},{"v":{"k":[1,0,0]}},{},{},{},{"v":{"k":1}}]}]}]})",6,40);
    controls("text",R"({"v":"5.7","w":80,"h":32,"ip":0,"op":6,"fr":20,"layers":[
        {"ty":5,"ks":{"p":{"k":[4,22]}},"t":{"d":{"k":[
         {"t":0,"s":{"t":"AbC","tr":50,"s":18,"fc":[1,0,0],"sc":[0,0,1],"sw":1}},
         {"t":3,"s":{"t":"XYZ","tr":50,"s":18,"fc":[1,0,0],"sc":[0,0,1],"sw":1}}
        ]}}}]})",6,50);
    controls("smil",R"xml(<svg width="80" height="32" xmlns="http://www.w3.org/2000/svg">
        <defs><mask id="clip"><rect width="68" height="32" fill="white"/></mask></defs>
        <g mask="url(#clip)"><rect width="20" height="32" fill="blue" style="filter:invert(100%)">
          <animate attributeName="x" from="0" to="60" dur="400ms" repeatCount="indefinite"/>
        </rect></g>
        <text x="4" y="26" font-size="15">Test<tspan font-weight="bold"> S</tspan></text>
        </svg>)xml",10,40);
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
