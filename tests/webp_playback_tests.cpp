#include "webp_playback.hpp"
#include <iostream>
#include <stdexcept>
#include <utility>
namespace {
using B=std::vector<std::uint8_t>;
void check(bool v){if(!v)throw std::runtime_error("WebP playback assertion");}
cpv::WebpAnimationFrame f(unsigned x,std::uint32_t duration,std::array<std::uint8_t,4> p,bool dispose=false){
    cpv::WebpAnimationFrame r;r.x=x;r.duration_ms=duration;r.dispose_background=dispose;
    r.no_blend=true;r.alpha_hint=p[3]!=255;r.codec=cpv::WebpCodec::vp8l;
    r.image={1,1,B(p.begin(),p.end())};return r;
}
cpv::WebpAnimation animation(std::uint16_t loops){
    cpv::WebpAnimation a;a.width=4;a.height=1;a.loop_count=loops;a.background_bgra={5,6,7,255};
    a.frames={f(0,0,{1,2,3,255}),f(2,1,{4,5,6,128},true),f(2,10,{7,8,9,255}),f(2,0xffffff,{10,11,12,255},true)};
    return a;
}
}
int main(){try{
    unsigned checks=0;
    for(auto loops:{0,1,2,65535}){
        cpv::WebpPlayback p(animation(static_cast<std::uint16_t>(loops)));
        const auto first=p.image().pixels;
        check(first==B({1,2,3,255,0,0,0,0,0,0,0,0,0,0,0,0}));
        const auto* storage=p.image().pixels.data();
        const unsigned limit=loops==1?1:loops==2?2:3;
        for(unsigned play=0;play<limit;++play){
            check(!p.finished()&&p.index()==0&&p.completed_plays()==play&&p.delay_ms()==10&&p.image().pixels==first);
            for(unsigned j=1;j<4;++j){
                check(p.advance()&&p.index()==j&&p.completed_plays()==play);
                check(p.delay_ms()==(j==3?0xffffffu:10u)&&p.image().pixels.data()==storage);
                ++checks;
            }
            const auto last=p.image().pixels;
            check(last[8]==10&&last[11]==255);
            const bool done=loops!=0&&play+1==static_cast<unsigned>(loops);
            check(p.advance()!=done&&p.completed_plays()==play+1);
            if(done){
                check(p.finished()&&p.index()==3&&p.image().pixels==last);
                check(!p.advance()&&p.completed_plays()==play+1&&p.image().pixels==last);
            }else check(!p.finished()&&p.index()==0&&p.image().pixels==first);
        }
    }
    // Full uint16 loop count, not GIF additional repeats.
    auto a=animation(65535);a.frames.resize(2);
    cpv::WebpPlayback long_run(std::move(a));
    unsigned advances=0;
    while(long_run.advance())++advances;
    check(advances==131069&&long_run.completed_plays()==65535&&long_run.index()==1&&long_run.finished());
    for(auto loops:{0,1,2}){
        auto single=animation(static_cast<std::uint16_t>(loops));single.frames.resize(1);
        cpv::WebpPlayback p(std::move(single));
        const auto image=p.image().pixels;
        check(p.finished()&&!p.advance()&&p.index()==0&&p.image().pixels==image);
    }
    auto empty=animation(1);empty.frames.clear();
    bool rejected=false;try{cpv::WebpPlayback p(std::move(empty));}catch(const std::runtime_error&){rejected=true;}
    check(rejected);
    auto odd=animation(1);odd.frames[0].duration_ms=9;odd.frames[1].duration_ms=11;
    cpv::WebpPlayback timing(std::move(odd));check(timing.delay_ms()==10&&timing.advance()&&timing.delay_ms()==11);
    std::cout<<"WebP playback: "<<checks<<" frame advances, 65535 total plays, finite/infinite/single/reset/timing PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
