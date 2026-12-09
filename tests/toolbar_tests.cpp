#include "toolbar_art.hpp"
#include <iostream>
#include <stdexcept>
using namespace cpv;
using namespace cpv::toolbar;
void check(bool b){if(!b)throw std::runtime_error("toolbar sprite test failed");}
int main(){try{
    for(const auto& group:{standard,large})for(auto spec:group){
        Image sheet{spec.width*4,spec.height,std::vector<std::uint8_t>(std::size_t(spec.width)*spec.height*16)};
        for(unsigned y=0;y<sheet.height;++y)for(unsigned x=0;x<sheet.width;++x){
            auto i=(std::size_t(y)*sheet.width+x)*4;
            sheet.pixels[i]=static_cast<std::uint8_t>(x/spec.width);
            sheet.pixels[i+1]=static_cast<std::uint8_t>(x%spec.width);
            sheet.pixels[i+2]=static_cast<std::uint8_t>(y);
            sheet.pixels[i+3]=static_cast<std::uint8_t>((x+y)%256);
        }
        for(unsigned s=0;s<4;++s){
            auto f=frame(sheet,spec,static_cast<State>(s));
            check(f.width==spec.width&&f.height==spec.height);
            for(unsigned y=0;y<f.height;++y)for(unsigned x=0;x<f.width;++x){
                auto a=(std::size_t(y)*f.width+x)*4;
                auto b=(std::size_t(y)*sheet.width+x+s*spec.width)*4;
                for(unsigned c=0;c<4;++c)check(f.pixels[a+c]==sheet.pixels[b+c]);
            }
        }
    }
    Image alpha{3,1,{200,100,50,0,200,100,50,128,200,100,50,255}};
    auto result=composite(alpha,20,40,60);
    check(result.pixels==std::vector<std::uint8_t>({20,40,60,255,110,70,55,255,200,100,50,255}));
    check(alpha.pixels[3]==0&&alpha.pixels[7]==128);
    bool rejected=false;try{frame(alpha,standard[0],State::normal);}catch(const std::runtime_error&){rejected=true;}check(rejected);
    for(bool big:{false,true}){
        const auto& specs=big?panelLarge:panelStandard;
        std::array<Image,5> pieces;
        std::array<const Image*,5> ptr{};
        for(unsigned i=0;i<5;++i){
            auto s=specs[i];pieces[i]={s.width,s.height,std::vector<std::uint8_t>(std::size_t(s.width)*s.height*4)};
            for(std::size_t j=0;j<pieces[i].pixels.size();j+=4){pieces[i].pixels[j]=static_cast<std::uint8_t>(20+i);pieces[i].pixels[j+3]=255;}
            ptr[i]=&pieces[i];
        }
        const auto l=panel_layout(big);auto panel=panel_background(big,ptr,100,100,100);
        check(panel.width==l.width&&panel.height==l.height);
        auto pixel=[&](unsigned x,unsigned y){return panel.pixels[(std::size_t(y)*panel.width+x)*4];};
        check(pixel(0,l.height/2)==20&&pixel(l.width-1,l.height/2)==21);
        check(pixel(specs[0].width,l.height/2)==22&&pixel(l.center,l.height/2)==24);
        for(auto x:l.separators)check(pixel(x,l.height/2)==23);
        for(auto b:l.buttons)check(b.x+b.width<=l.width&&b.y+b.height<=l.height);
        auto before=panel;Image half{1,1,{200,0,0,128}};
        blend_at(panel,half,0,l.height/2);check(pixel(0,l.height/2)==110);
        check(before.pixels[(std::size_t(l.height/2)*l.width)*4]==20);
        bool reject=false;try{blend_at(panel,half,l.width,0);}catch(const std::runtime_error&){reject=true;}check(reject);
        auto wrong=ptr;wrong[0]=nullptr;reject=false;try{panel_background(big,wrong,0,0,0);}catch(const std::runtime_error&){reject=true;}check(reject);
    }
    std::cout<<"Toolbar panel geometry, tiles, caps, separators and alpha PASS 2/2\n";
    std::cout<<"Toolbar crop 64/64 frames, source alpha and composite PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}}
