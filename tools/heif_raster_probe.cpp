#include "heif_raster.hpp"
#include <iostream>
#include <stdexcept>
#include <utility>
namespace {
cpv::Image read_image(){
    unsigned w,h;if(!(std::cin>>w>>h)||!w||!h||w>64||h>64)throw std::runtime_error("probe geometry");
    cpv::Image p{w,h,std::vector<std::uint8_t>(std::size_t(w)*h*4)};
    for(auto& v:p.pixels){unsigned n;if(!(std::cin>>n)||n>255)throw std::runtime_error("probe pixel");v=static_cast<std::uint8_t>(n);}
    return p;
}
}
int main(){try{
    using namespace cpv;unsigned id,op;
    while(std::cin>>id){
        if(!(std::cin>>op)||op>3)return 2;
        Image im;
        if(op==0){
            unsigned n;if(!(std::cin>>n)||n>8)return 2;
            im=read_image();
            for(unsigned i=0;i<n;++i){
                unsigned type,value;if(!(std::cin>>type>>value)||type>1||value>(type?1u:3u))return 2;
                if(type)im=heif_mirror(std::move(im),{static_cast<std::uint8_t>(value)});
                else im=heif_rotate(std::move(im),{static_cast<std::uint8_t>(value)});
            }
        }else if(op==1){
            HeifAperture a;
            if(!(std::cin>>a.width_n>>a.width_d>>a.height_n>>a.height_d>>a.horizontal_n>>a.horizontal_d>>a.vertical_n>>a.vertical_d))return 2;
            im=heif_crop(read_image(),a);
        }else if(op==2){
            unsigned len;if(!(std::cin>>len)||len>12)return 2;
            std::vector<std::uint8_t> payload(len);
            for(auto& v:payload){unsigned n;if(!(std::cin>>n)||n>255)return 2;v=static_cast<std::uint8_t>(n);}
            auto g=parse_heif_grid(payload);if(g.rows*g.columns>16)return 2;
            std::vector<Image> tiles;
            for(unsigned i=0;i<g.rows*g.columns;++i)tiles.push_back(read_image());
            im=compose_heif_grid(g,tiles);
        }else{
            unsigned depth;if(!(std::cin>>depth)||(depth!=8&&depth!=10))return 2;
            im=read_image();std::vector<std::uint16_t> a(std::size_t(im.width)*im.height);
            for(auto& v:a){unsigned n;if(!(std::cin>>n)||n>=(1u<<depth))return 2;v=static_cast<std::uint16_t>(n);}
            heif_apply_alpha(im,a,im.width,im.height,depth);
        }
        std::cout<<id<<' '<<im.width<<' '<<im.height;
        for(auto v:im.pixels)std::cout<<' '<<unsigned(v);std::cout<<'\n';
    }
    return std::cin.eof()?0:2;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
