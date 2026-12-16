#include "embedded_graphics.hpp"
#include "toolbar_art.hpp"
#include "toolbar_scale.hpp"
#include <iostream>
#include <map>
#include <set>
#include <stdexcept>
using namespace cpv;
namespace art=cpv::toolbar;
static void check(bool ok){if(!ok)throw std::runtime_error("toolbar DPI invariant");}
int main(){
    std::map<size_t,Image> cache;
    auto sheet=[&](art::Sheet a)->const Image&{
        if(!cache.contains(a.index))cache[a.index]=embedded_graphics_image(a.index);
        return cache.at(a.index);
    };
    unsigned cases=0,placements=0;
    for(int dpi:{96,120,144,168,192,216,240,288,336,384,432,480}){
        const bool large=dpi>=120;
        const auto l=art::panel_layout(large);
        const auto& pieces=large?art::panelLarge:art::panelStandard;
        const auto& buttons=large?art::large:art::standard;
        std::array<const Image*,5> parts{};
        for(unsigned i=0;i<5;++i)parts[i]=&sheet(pieces[i]);
        const auto panel=art::panel_background(large,parts,240,240,240);
        int base=large?120:96;
        const int w=(int(l.width)*dpi+base/2)/base,h=(int(l.height)*dpi+base/2)/base;
        for(int width:{3840,7680,15360}){
            int height=width*9/16,top=height-(33*dpi+48)/96-h/2;
            check(w<=width&&top>=height-(66*dpi+48)/96&&top+h<=height);
            ++placements;
        }
        auto dx=[&](unsigned i){return int((i*w+l.width/2)/l.width);};
        auto dy=[&](unsigned i){return int((i*h+l.height/2)/l.height);};
        std::set<std::vector<std::uint8_t>> distinct;
        for(auto state:{art::State::disabled,art::State::normal,art::State::hover,art::State::pressed}){
            auto composite=panel;
            for(unsigned i=0;i<7;++i){
                auto spec=buttons[i<2?i:i+1];auto pos=l.buttons[i];
                art::blend_at(composite,art::frame(sheet(spec),spec,state),pos.x,pos.y);
            }
            const auto full=art::enlarged_region(composite,w,h,0,0,w,h);
            if(dpi<=120)check(full.pixels==composite.pixels);
            for(auto b:l.buttons){
                int x=dx(b.x),y=dy(b.y),cx=dx(b.x+b.width)-x,cy=dy(b.y+b.height)-y;
                const auto tile=art::enlarged_region(composite,w,h,x,y,cx,cy);
                for(int j=0;j<cy;++j)
                    check(std::equal(tile.pixels.data()+4*j*cx,tile.pixels.data()+4*(j+1)*cx,full.pixels.data()+4*((y+j)*w+x)));
                ++cases;
            }
            distinct.insert(full.pixels);
        }
        check(distinct.size()==4);
    }
    check(cases==336&&placements==36);
    std::cout<<"Native artwork: "<<cases<<" toolbar crops, "<<placements<<" UHD layouts, 12 scales, 4 distinct states PASS\n";
}
