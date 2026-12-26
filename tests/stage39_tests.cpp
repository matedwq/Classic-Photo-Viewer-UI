#include "image_decode.hpp"
#include "thumbnail_decode.hpp"
#include "viewer_playback.hpp"
#include "webp_vp8.hpp"
#include <chrono>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {
using namespace cpv;
using Bytes=std::vector<std::uint8_t>;
void require(bool ok,const char* why){
    if(!ok)throw std::runtime_error(why);
}
Image svg(std::string content){
    auto doc="<svg width='32' height='16'>"+content+"</svg>";
    Bytes data(doc.begin(),doc.end());
    auto image=decode_image(data);
    auto expected=image.pixels;
    for(std::size_t i=0;i<expected.size();i+=4)
        for(unsigned k=0;k<3;++k)
            expected[i+k]=std::uint8_t((unsigned(expected[i+k])*expected[i+3]+127)/255);
    require(decode_thumbnail(data,32).bitmap.pixels==expected,"SVG poster");
    return image;
}
void vectors(){
    auto base=svg("<rect x='8' width='8' height='8' fill='blue'/>");
    require(svg("<rect transform='translateX(8px) scaleY(50%) skew(0deg,0rad)' width='8' height='16' fill='blue'/>").pixels==base.pixels,
            "CSS units");
    require(svg("<text x='4' y='14' style='text-transform:uppercase'>abc</text>").pixels==
            svg("<text x='4' y='14'>ABC</text>").pixels,"text case");
    auto gradient=svg("<defs><linearGradient id='a' color='blue'><stop stop-color='currentColor'/>"
        "<stop offset='100%' stop-color='currentColor'/></linearGradient></defs>"
        "<rect x='8' width='8' height='8' fill='url(#a)'/>");
    require(gradient.pixels==base.pixels,"gradient inherited colour");
    auto mask=svg("<defs><mask id='m'><rect width='32' height='16' fill='black'/></mask></defs>"
        "<rect mask='url(#m)' mask-mode='alpha' x='8' width='8' height='8' fill='blue'/>");
    require(mask.pixels==base.pixels,"alpha overrides luminance");
    std::string filter="<defs><filter id='f' filterUnits='userSpaceOnUse' x='0' y='0' width='32' height='16'>"
        "<feFlood flood-color='red' result='map'/><feDisplacementMap in='SourceGraphic' in2='map' "
        "xChannelSelector='R' yChannelSelector='B' scale='";
    auto apply=[&](std::string scale){return svg(filter+scale+"'/></filter></defs>"
        "<rect x='10' y='0' width='8' height='8' fill='blue' filter='url(#f)'/>");};
    require(apply("4").pixels==svg("<rect x='8' y='2' width='8' height='8' fill='blue'/>").pixels,"displacement");
    auto half=apply("1");
    auto i=4*(9+32*2);
    require(half.pixels[i]==255&&half.pixels[i+3]==128,"straight alpha at shifted edge");
}
// Check the buffered boolean reader against a bit-at-a-time implementation,
// including the exact decision on which a truncated partition runs out.
void partitions(){
    unsigned seed=127;
    auto next=[&]{seed=seed*1664525u+1013904223u;return seed>>24;};
    for(unsigned n=1;n<=512;++n){
        Bytes data(n);
        for(auto& v:data)v=std::uint8_t(next());
        if(data.front()==255){
            bool failed=false;
            try{Vp8Bool malformed(data);}catch(const std::runtime_error&){failed=true;}
            require(failed,"initial VP8 range");
            data.front()=254;
        }
        Vp8Bool reader(data);
        unsigned value=data[0],range=255,bit=8;
        for(;;){
            auto prob=next(),split=1+((range-1)*prob>>8);
            bool expected=value>=split;
            if(expected){range-=split;value-=split;}else range=split;
            while(range<128&&bit<n*8){
                value=2*value+((data[bit/8]>>(7-bit%8))&1);
                range*=2;++bit;
            }
            if(range<128){
                bool failed=false;
                try{reader.read(prob);}catch(const std::runtime_error&){failed=true;}
                require(failed,"partition boundary");
                break;
            }
            require(reader.read(prob)==expected,"partition bit");
        }
    }
}
void cadence(){
    using namespace std::chrono;
    using Time=time_point<steady_clock,nanoseconds>;
    for(unsigned hz:{60,90,120,144,165,240})for(unsigned fps:{24,30,60,90,120,144,165,240}){
        if(fps>hz)continue;
        Apng a;a.width=a.height=1;a.plays=1;
        ApngFrame f;f.image={1,1,{0,0,0,255}};f.delay_num=1;f.delay_den=std::uint16_t(fps);
        a.frames.assign(fps,f);
        ViewerPlayback p(std::move(a));
        Time due{},tick{};
        do{
            auto period=nanoseconds(p.presentation_ns());
            due=frame_deadline(due,tick,period);
            auto next=(due.time_since_epoch().count()*hz+999999999)/1000000000;
            tick=Time(nanoseconds(next*1000000000/hz));
            require(tick>=due&&tick-due<=nanoseconds(1000000000/hz+1),"refresh interval");
        }while(p.advance());
        require(due>=Time(1s-120ns)&&due<=Time(1s+120ns)&&p.finished(),"one second of APNG");
        require(frame_deadline(due,due+100ms,10ms)==due+110ms,"late presentation");
    }
    WebpAnimation a;a.width=a.height=1;
    for(unsigned delay:{0,4,6,8,17}){
        WebpAnimationFrame f;f.duration_ms=delay;f.image={1,1,{0,0,0,255}};
        a.frames.push_back(f);
    }
    ViewerPlayback p(std::move(a));
    for(auto delay:{10000000,4166667,6000000,8000000,17000000}){
        require(p.presentation_ns()==std::uint64_t(delay),"WebP source duration");p.advance();
    }
}
}
int main()try{
    partitions();vectors();cadence();
    std::cout<<"VP8 partitions, SVG and 60-240 Hz virtual presentation PASS\n";
    return 0;
}catch(const std::exception& e){
    std::cerr<<e.what()<<'\n';return 1;
}
