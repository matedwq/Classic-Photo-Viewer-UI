#include "heif_raster.hpp"
#include <iostream>
#include <stdexcept>
int main(){try{
    using namespace cpv;
    Image p{3,2,{1,11,21,31,2,12,22,32,3,13,23,33,4,14,24,34,5,15,25,35,6,16,26,36}};
    auto expect=[](const Image& im,unsigned w,unsigned h,std::initializer_list<unsigned> values){
        if(im.width!=w||im.height!=h||im.pixels.size()!=4*values.size())throw std::runtime_error("geometry");
        std::size_t i=0;for(auto n:values){
            for(unsigned c=0;c<4;++c)if(im.pixels[4*i+c]!=n+10*c)throw std::runtime_error("pixel");
            ++i;
        }
    };
    expect(heif_rotate(p,{0}),3,2,{1,2,3,4,5,6});
    expect(heif_rotate(p,{1}),2,3,{3,6,2,5,1,4});
    expect(heif_rotate(p,{2}),3,2,{6,5,4,3,2,1});
    expect(heif_rotate(p,{3}),2,3,{4,1,5,2,6,3});
    expect(heif_mirror(p,{0}),3,2,{4,5,6,1,2,3});
    expect(heif_mirror(p,{1}),3,2,{3,2,1,6,5,4});
    expect(heif_crop(p,{2,1,1,1,1,2,1,2}),2,1,{5,6});
    expect(heif_crop(p,{2,1,1,1,-1,2,-1,2}),2,1,{1,2});
    std::vector<std::uint8_t> short_grid{0,0,0,1,0,5,0,2};
    auto g=parse_heif_grid(short_grid);
    expect(compose_heif_grid(g,std::vector<Image>{p,p}),5,2,{1,2,3,1,2,4,5,6,4,5});
    std::vector<std::uint8_t> long_grid{0,1,1,0,0,0,0,3,0,0,0,3};
    expect(compose_heif_grid(parse_heif_grid(long_grid),std::vector<Image>{p,p}),3,3,{1,2,3,4,5,6,1,2,3});
    unsigned alpha_cases=0;
    for(unsigned depth:{8u,10u,12u}){
        unsigned max=(1u<<depth)-1;Image im{max+1,1,std::vector<std::uint8_t>((max+1)*4,77)};
        std::vector<std::uint16_t> a(max+1);
        for(unsigned i=0;i<=max;++i)a[i]=static_cast<std::uint16_t>(i);
        heif_apply_alpha(im,a,max+1,1,depth);
        for(unsigned i=0;i<=max;++i){
            for(unsigned c=0;c<3;++c)if(im.pixels[4*i+c]!=77)return 1;
            if(im.pixels[4*i+3]!=(i*255+max/2)/max)return 1;
            ++alpha_cases;
        }
        heif_apply_alpha(im,a,max+1,1,depth,true);
        for(unsigned i=0;i<=max;++i){
            unsigned v=i?(77*max+i/2)/i:0;
            if(v>255)v=255;
            for(unsigned c=0;c<3;++c)if(im.pixels[4*i+c]!=v)return 1;
            if(im.pixels[4*i+3]!=(i*255+max/2)/max)return 1;
        }
    }
    unsigned invalid=0;
    auto bad=[&](auto f){try{f();}catch(const std::runtime_error&){++invalid;return;}throw std::runtime_error("invalid accepted");};
    bad([&]{heif_rotate(p,{4});});bad([&]{heif_mirror(p,{2});});
    bad([&]{heif_crop(p,{3,2,1,1,0,1,0,1});});
    bad([&]{heif_crop(p,{2,1,1,1,0,1,0,1});});
    bad([&]{heif_crop(p,{4,1,1,1,0,1,0,1});});
    bad([&]{heif_crop(p,{1,1,1,1,0,0,0,1});});
    bad([&]{auto q=short_grid;q[0]=1;parse_heif_grid(q);});
    bad([&]{auto q=short_grid;q[1]=2;parse_heif_grid(q);});
    bad([&]{auto q=short_grid;q.pop_back();parse_heif_grid(q);});
    bad([&]{auto q=short_grid;q[2]=q[3]=255;parse_heif_grid(q);});
    bad([&]{compose_heif_grid(g,std::vector<Image>{p});});
    bad([&]{auto q=g;q.width=7;compose_heif_grid(q,std::vector<Image>{p,p});});
    bad([&]{auto q=g;q.width=3;compose_heif_grid(q,std::vector<Image>{p,p});});
    bad([&]{compose_heif_grid(g,std::vector<Image>{p,heif_rotate(p,{1})});});
    bad([&]{auto q=p;heif_apply_alpha(q,std::vector<std::uint16_t>(5),3,2,8);});
    bad([&]{auto q=p;heif_apply_alpha(q,std::vector<std::uint16_t>(6,256),3,2,8);});
    bad([&]{auto q=p;heif_apply_alpha(q,std::vector<std::uint16_t>(6),3,2,14);});
    bad([&]{auto q=p;q.pixels.pop_back();heif_rotate(q,{0});});
    std::cout<<"HEIF raster 10 geometry anchors / "<<alpha_cases<<" alpha values / "<<invalid<<" invalid rejected PASS\n";
    return alpha_cases==5376&&invalid==18?0:1;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
