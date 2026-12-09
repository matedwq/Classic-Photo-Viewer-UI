#include "apng_playback.hpp"
#include <iostream>
#include <stdexcept>
using namespace cpv;
void require(bool b,const char* msg){if(!b)throw std::runtime_error(msg);}
ApngFrame f(unsigned x,unsigned a,unsigned d,unsigned den){
    ApngFrame frame;frame.x=x;frame.image={1,1,{0,0,255,static_cast<std::uint8_t>(a)}};
    frame.delay_num=static_cast<std::uint16_t>(d);frame.delay_den=static_cast<std::uint16_t>(den);
    return frame;
}
Apng animation(unsigned plays){
    Apng a;a.width=2;a.height=1;a.plays=plays;a.poster={2,1,{255,255,255,255,255,255,255,255}};
    a.frames={f(0,255,0,0),f(1,128,7,30)};return a;
}
int main(){try{
    for(unsigned plays:{0u,1u,3u}){
        ApngPlayback p(animation(plays));
        auto initial=p.image().pixels;
        require(initial==std::vector<std::uint8_t>{0,0,255,255,0,0,0,0},"poster leaked");
        for(unsigned i=0;i<(plays?plays:5);++i){
            require(p.index()==0&&p.delay_ms()==10&&!p.finished(),"first delay/index");
            require(p.advance()&&p.index()==1&&p.delay_ms()==234,"second delay/index");
            auto final=p.image().pixels;
            require(final==std::vector<std::uint8_t>{0,0,255,255,0,0,255,128},"second frame");
            if(plays&&i+1==plays){
                require(!p.advance()&&p.finished()&&p.completed_plays()==plays&&p.image().pixels==final&&!p.advance(),"finite stop");
            }else require(p.advance()&&p.index()==0&&p.image().pixels==initial,"loop reset");
        }
    }
    auto a=animation(1);a.frames={f(0,255,65535,1)};ApngPlayback p(std::move(a));
    require(p.delay_ms()==65535000&&!p.advance()&&p.finished(),"single frame and maximum delay");
    std::cout<<"APNG playback: finite/infinite, poster isolation, reset, 10ms floor, rational delay and terminal frame PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
