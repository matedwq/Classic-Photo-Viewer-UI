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
    std::cout<<"Toolbar crop 64/64 frames, source alpha and composite PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}}
