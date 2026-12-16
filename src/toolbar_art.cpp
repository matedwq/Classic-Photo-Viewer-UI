#include "toolbar_art.hpp"
#include <algorithm>
#include <stdexcept>
namespace cpv::toolbar {
namespace {
bool valid(const Image& im){
    return im.width&&im.height&&im.width<=4096&&im.height<=4096&&im.pixels.size()==std::size_t(im.width)*im.height*4;
}
void blend_region(Image& out,const Image& src,unsigned x,unsigned y,unsigned width){
    if(!valid(out)||!valid(src)||!width||width>src.width||x>out.width||width>out.width-x||y>out.height||src.height>out.height-y)
        throw std::runtime_error("invalid panel bounds");
    for(unsigned row=0;row<src.height;++row)for(unsigned col=0;col<width;++col){
        auto s=(std::size_t(row)*src.width+col)*4,d=(std::size_t(y+row)*out.width+x+col)*4;
        const unsigned a=src.pixels[s+3];
        for(unsigned c=0;c<3;++c)out.pixels[d+c]=static_cast<std::uint8_t>((unsigned(src.pixels[s+c])*a+unsigned(out.pixels[d+c])*(255-a)+127)/255);
        out.pixels[d+3]=255;
    }
}
}
PanelLayout panel_layout(bool largeDpi){
    const auto& b=largeDpi?large:standard;
    const auto& p=largeDpi?panelLarge:panelStandard;
    constexpr unsigned controls[]={0,1,3,4,5,6,7};
    PanelLayout out{};out.height=p[4].height;
    unsigned x=p[0].width;
    const unsigned gap=largeDpi?4:3;
    for(unsigned i=0;i<7;++i){
        if(i==2||i==5){x+=gap;out.separators[i==2?0:1]=x;x+=p[3].width+gap;}
        const auto s=b[controls[i]];
        if(i==3){
            auto span=std::max(s.width,p[4].width);
            out.center=x+(span-p[4].width)/2;
            out.buttons[i]={x+(span-s.width)/2,(out.height-s.height)/2,s.width,s.height};
            x+=span;
        }else{
            out.buttons[i]={x,(out.height-s.height)/2,s.width,s.height};x+=s.width;
        }
    }
    out.width=x+p[1].width;return out;
}
void blend_at(Image& opaque,const Image& source,unsigned x,unsigned y){blend_region(opaque,source,x,y,source.width);}
Image panel_background(bool largeDpi,const std::array<const Image*,5>& pieces,std::uint8_t blue,std::uint8_t green,std::uint8_t red){
    const auto& specs=largeDpi?panelLarge:panelStandard;
    for(unsigned i=0;i<5;++i)if(!pieces[i]||!valid(*pieces[i])||pieces[i]->width!=specs[i].width||pieces[i]->height!=specs[i].height)
        throw std::runtime_error("invalid original panel piece");
    const auto l=panel_layout(largeDpi);
    Image out{l.width,l.height,std::vector<std::uint8_t>(std::size_t(l.width)*l.height*4)};
    for(std::size_t i=0;i<out.pixels.size();i+=4){out.pixels[i]=blue;out.pixels[i+1]=green;out.pixels[i+2]=red;out.pixels[i+3]=255;}
    const auto y=[&](unsigned i){return (l.height-pieces[i]->height)/2;};
    const auto right=l.width-pieces[1]->width;
    blend_at(out,*pieces[0],0,y(0));blend_at(out,*pieces[1],right,y(1));
    auto tile=[&](unsigned x,unsigned end){
        while(x<end){auto n=std::min(pieces[2]->width,end-x);blend_region(out,*pieces[2],x,y(2),n);x+=n;}
    };
    tile(pieces[0]->width,l.center);
    blend_at(out,*pieces[4],l.center,y(4));
    tile(l.center+pieces[4]->width,right);
    for(auto x:l.separators)blend_at(out,*pieces[3],x,y(3));
    return out;
}
Image frame(const Image& sheet,Sheet spec,State state){
    const auto n=static_cast<unsigned>(state);
    if(n>=4||!spec.width||!spec.height||spec.width>4096||spec.height>4096||
       sheet.width!=spec.width*4||sheet.height!=spec.height||
       sheet.pixels.size()!=std::size_t(sheet.width)*sheet.height*4)
        throw std::runtime_error("invalid toolbar sprite");
    Image out{spec.width,spec.height,std::vector<std::uint8_t>(std::size_t(spec.width)*spec.height*4)};
    for(std::size_t y=0;y<spec.height;++y){
        auto from=(y*sheet.width+n*spec.width)*4;
        std::copy_n(sheet.pixels.data()+from,std::size_t(spec.width)*4,out.pixels.data()+y*spec.width*4);
    }
    return out;
}
Image composite(const Image& source,std::uint8_t blue,std::uint8_t green,std::uint8_t red){
    if(source.pixels.size()%4)throw std::runtime_error("invalid BGRA pixels");
    Image out=source;const unsigned bg[]={blue,green,red};
    for(std::size_t i=0;i<out.pixels.size();i+=4){
        const unsigned alpha=out.pixels[i+3];
        for(unsigned c=0;c<3;++c)out.pixels[i+c]=static_cast<std::uint8_t>((unsigned(out.pixels[i+c])*alpha+bg[c]*(255-alpha)+127)/255);
        out.pixels[i+3]=255;
    }
    return out;
}
}
