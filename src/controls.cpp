#include "controls.hpp"
#include "png.hpp"
#include <algorithm>
#include <stdexcept>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace cpv::controls {
using Bytes=std::span<const std::uint8_t>;
namespace {
constexpr unsigned stride=2+symbolCount;
constexpr unsigned count=unsigned(profiles.size())*stride;
#ifdef _WIN32
Bytes resource() {
    static const auto data=[]()->Bytes {
        const auto h=GetModuleHandleW(nullptr);
        auto res=FindResourceW(h,MAKEINTRESOURCEW(102),MAKEINTRESOURCEW(10));
        if(!res)throw std::runtime_error("UI resource missing");
        auto mem=LoadResource(h,res);
        auto p=static_cast<const std::uint8_t*>(LockResource(mem));
        if(!p)throw std::runtime_error("UI resource unavailable");
        return {p,SizeofResource(h,res)};
    }();
    return data;
}
#else
Bytes resourceBytes;
Bytes resource(){return resourceBytes;}
#endif
int profile(int dpi) {
    auto it=std::lower_bound(profiles.begin(),profiles.end(),dpi);
    return int((it==profiles.end()?it-1:it)-profiles.begin());
}
Image unpack(unsigned index) {
    auto data=resource();
    constexpr unsigned header=4*(count+1);
    if(index>=count || data.size()<header)throw std::runtime_error("invalid artwork index");
    auto offset=[&](unsigned i){
        auto p=data.data()+4*i;
        return unsigned(p[0])|(unsigned(p[1])<<8)|(unsigned(p[2])<<16)|(unsigned(p[3])<<24);
    };
    const unsigned a=offset(index),b=offset(index+1);
    if(a<header || b<=a || b>data.size() || offset(count)!=data.size())
        throw std::runtime_error("invalid artwork bounds");
    return decode_png(data.subspan(a,b-a));
}
Image crop(const Image& im,toolbar::Rect b) {
    if(!b.width||!b.height||b.x+b.width>im.width||b.y+b.height>im.height)
        throw std::runtime_error("invalid button crop");
    Image out{b.width,b.height,std::vector<std::uint8_t>(4*b.width*b.height)};
    for(unsigned y=0;y<b.height;++y)
        std::copy_n(im.pixels.data()+4*((b.y+y)*im.width+b.x),4*b.width,out.pixels.data()+4*y*b.width);
    return out;
}
// Derive each state once from its antialiased normal tile. The disabled
// variant keeps the neutral plate. Highlighting follows the control outline.
Image shade(const Image& normal,unsigned id,toolbar::State state) {
    Image im=normal;
    for(unsigned y=0;y<im.height;++y)for(unsigned x=0;x<im.width;++x) {
        auto* p=im.pixels.data()+4*(y*im.width+x);
        const int b=p[0],g=p[1],r=p[2];
        if(state==toolbar::State::disabled) {
            const int l=(b*11+g*59+r*30)/100;
            if(std::max({b,g,r})-std::min({b,g,r})>10)
                p[0]=p[1]=p[2]=std::uint8_t((l*4+237*6)/10);
            continue;
        }
        const double dx=(2.*x+1)/im.width-1,dy=(2.*y+1)/im.height-1;
        double coverage;
        if(id==4)coverage=std::clamp((1-dx*dx-dy*dy*1.36)*12,0.,1.);
        else coverage=std::clamp((1-std::max(dx*dx,dy*dy))*(1.7-dx*dx*dy*dy)*4,0.,1.);
        const bool pressed=state==toolbar::State::pressed;
        const int t=int(coverage*(pressed?88:60));
        auto mix=[&](int value,int accent){return std::uint8_t((value*(256-t)+accent*t+128)/256);};
        p[0]=mix(b,pressed?178:255); p[1]=mix(g,pressed?90:190); p[2]=mix(r,pressed?27:113);
    }
    return im;
}
}
#ifndef _WIN32
void setTestResource(Bytes b){resourceBytes=b;}
#endif
void Panel::prepare(int dpi,unsigned background) {
    const unsigned index=profile(dpi);
    const int src=profiles[index];
    if(src==sourceDpi && background==face)return;
    auto base=unpack(index*stride),other=unpack(index*stride+1);
    const auto layout=toolbar::panel_layout(src>=120);
    const auto grid=src>=120?120:96;
    if(base.width!=scaled(layout.width,src,grid)||base.height!=scaled(layout.height,src,grid))
        throw std::runtime_error("invalid panel size");
    auto rgb=[&](unsigned c){return std::uint8_t(background>>c);};
    for(std::size_t j=0;j<base.pixels.size();j+=4) {
        auto* p=base.pixels.data()+j;
        const int a=p[3];
        if(a==255)continue;
        for(unsigned i=0;i<3;++i)p[i]=std::uint8_t((p[i]*a+rgb((2-i)*8)*(255-a)+127)/255);
        p[3]=255;
    }
    // Drop the old bank before building another large DPI profile.
    *this=Panel{};
    for(unsigned id=0;id<8;++id) {
        auto rect=region(layout,id<2?id:id==2?1:id-1,base.width,base.height);
        auto& bank=controls[id];
        auto& plain=bank[unsigned(toolbar::State::normal)];
        plain=id==2?std::move(other):crop(base,rect);
        if(plain.width!=rect.width || plain.height!=rect.height)
            throw std::runtime_error("button size mismatch");
        for(auto state:{toolbar::State::disabled,toolbar::State::hover,toolbar::State::pressed})
            bank[unsigned(state)]=shade(plain,id,state);
    }
    normal=std::move(base);face=background;sourceDpi=src;
}
std::size_t Panel::bytes() const {
    auto total=normal.pixels.size();
    for(auto& bank:controls)for(auto& im:bank)total+=im.pixels.size();
    return total;
}
Image symbol(Symbol id,int dpi) {
    if(unsigned(id)>=symbolCount)throw std::invalid_argument("unknown UI symbol");
    return unpack(profile(dpi)*stride+2+unsigned(id));
}
Image preview(std::size_t index) {
    if(index>=count)throw std::out_of_range("UI preview");
    return unpack(unsigned(index));
}
void verify() {
    Panel p;
    for(int dpi:profiles) {
        p.prepare(dpi,0xf0f0f0);
        for(const auto& bank:p.controls)for(unsigned a=0;a<4;++a)for(unsigned b=0;b<a;++b)
            if(bank[a].pixels==bank[b].pixels)throw std::runtime_error("identical button states");
        if(p.controls[1][1].pixels==p.controls[2][1].pixels)throw std::runtime_error("identical zoom modes");
        for(unsigned s=0;s<symbolCount;++s) {
            auto im=symbol(Symbol(s),dpi);
            if(im.width!=scaled(side(Symbol(s)),dpi) || im.width!=im.height)
                throw std::runtime_error("wrong symbol dimensions");
        }
    }
}
} // namespace cpv::controls
