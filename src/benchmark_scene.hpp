#pragma once
#include <algorithm>
#include <cstdint>
#include <vector>
namespace cpv::bench {
// Integer coordinates, fixed seed. A row can be generated independently.
enum class Scene { landscape,city,portrait,night,graphics,transparency,entropy,motion };
struct Rgba { std::uint8_t r,g,b,a; };
inline unsigned noise(unsigned x,unsigned y) {
    auto n=x*0x9e3779b1u+y*0x85ebca77u+0x9d135ae1u;
    n=(n^(n>>16))*0x7feb352du;
    n=(n^(n>>15))*0x846ca68bu;
    return n^(n>>16);
}
inline Rgba sample(Scene scene,int x,int y,int w,int h,int frame=0) {
    int u=x*1024/w,v=y*768/h;
    int dx=u-512,dy=v-350;
    int r2=dx*dx+dy*dy;
    unsigned n=noise(x,y);
    auto byte=[](int z){return std::uint8_t(std::clamp(z,0,255));};
    auto rgb=[&](int r,int g,int b,int a=255){return Rgba{byte(r),byte(g),byte(b),byte(a)};};
    switch(scene){
    case Scene::landscape:{
        int ridge=235+std::abs(u%384-192)*3/4+std::abs(u%51-25);
        if(v<ridge)return rgb(38+v/2,115+v/3,211+v/10);
        if(v<470)return rgb(100-dy/5,134-dy/4,142-dy/4);
        int leaf=int(noise(x/5,y/5)%60);
        return rgb(45+leaf/2,62+leaf,32+leaf/4);
    }
    case Scene::city:
        if(v<100+int(noise(u/72,2)%300))return rgb(120+v/4,161+v/5,223);
        if(u%72<4||x%26<6||y%44<7)return rgb(57,61,73);
        return (noise(x/26,y/44)&7)<3?rgb(235,180,96):rgb(42,56,80+u%32);
    case Scene::portrait:{
        int radius=(dx*dx*2+dy*dy)/480;
        if(radius>190)return rgb(50+v/8,48+v/14,82);
        if(dy<-143+std::abs(dx)/4 || radius>178)return rgb(62,35,25);
        int eye=std::abs(dx)-74;
        if(eye*eye+dy*dy*5<590)return rgb(47,42,34);
        if(dx*dx+(dy-116)*(dy-116)*16<3400)return rgb(165,69,62);
        return rgb(248-radius/3+dx/9,191-radius/4+dx/8,156-radius/3+dx/7);
    }
    case Scene::night:{
        int grain=int(n%17)-8;
        if((n&1023)==0)return rgb(200,200,230);
        return rgb(15+grain,18+grain,22+v/12+grain);
    }
    case Scene::graphics:
        if(x%93<2||y%83<2)return rgb(22,47,82);
        return ((u/86+v/72)&1)?rgb(247,220,108):rgb(33,146,186);
    case Scene::transparency:return rgb(u/4,v/3,(x/32^y/32)&255,255-r2/1200);
    case Scene::entropy:return {std::uint8_t(n),std::uint8_t(n>>8),std::uint8_t(n>>16),255};
    case Scene::motion:
        dx=u-120-frame*70;
        if(dx*dx+dy*dy<10000)return rgb(255,112,32,240);
        return rgb(30+u/12,53+v/8,133,100+u/8);
    }
    return {};
}
inline std::vector<std::uint8_t> bitmap(unsigned w,unsigned h) {
    const unsigned stride=(3*w+3)&~3u;
    std::vector<std::uint8_t> b(54+stride*h);
    auto put=[&](unsigned p,unsigned n){for(unsigned i=0;i<4;++i)b[p+i]=std::uint8_t(n>>(8*i));};
    b[0]='B';b[1]='M';put(2,unsigned(b.size()));put(10,54);put(14,40);put(18,w);put(22,h);put(26,1+24*65536);
    for(unsigned y=0;y<h;++y)for(unsigned x=0;x<w;++x){
        auto c=sample(Scene::entropy,x,y,w,h);
        auto p=54+y*stride+3*x;
        b[p]=c.b;b[p+1]=c.g;b[p+2]=c.r;
    }
    return b;
}
}
