// Compare a saved rendering with a copy whose preview was disabled.
// Diagnostic only. No filenames, pixels or project metadata in the output.
#include "image_decode.hpp"
#include "scene.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace {
using namespace cpv;
constexpr unsigned edge=32;
using Grid=std::array<double,edge*edge*3>;

Grid measure(const char* name){
    std::ifstream f(name,std::ios::binary|std::ios::ate);
    const auto n=f.tellg();
    if(n<=0||n>128*1024*1024)throw std::runtime_error("input");
    f.seekg(0);
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(n));
    if(!f.read(reinterpret_cast<char*>(bytes.data()),n))throw std::runtime_error("read");
    bool preview=false,merged=false;
    Image image;
    if(scene_signature(bytes)){
        ScenePlayback player(bytes);
        image=player.take_still();
        preview=player.preview();
        merged=player.saved_composite();
    }else image=decode_for_viewer(bytes,preview,nullptr,nullptr,&merged);
    const auto w=image.width,h=image.height;
    if(!w||!h||image.pixels.size()!=std::size_t(w)*h*4)throw std::runtime_error("dimensions");
    // Average in normalized canvas cells over white. Give boundary pixels a
    // fractional weight so different preview sizes do not shift the grid.
    Grid cells{};
    for(unsigned y=0;y<h;++y){
        auto* p=image.pixels.data()+std::size_t(y)*w*4;
        for(unsigned x=0;x<w;++x,p+=4){
            for(unsigned j=y*edge/h;j<=((y+1)*edge-1)/h;++j){
                auto dy=std::min((y+1)*edge,(j+1)*h)-std::max(y*edge,j*h);
                for(unsigned i=x*edge/w;i<=((x+1)*edge-1)/w;++i){
                    auto dx=std::min((x+1)*edge,(i+1)*w)-std::max(x*edge,i*w);
                    auto q=cells.data()+3*(j*edge+i);
                    for(unsigned k=0;k<3;++k)
                        q[k]+=double(dx*dy)*(65025-(255-p[k])*p[3]);
                }
            }
        }
    }
    for(auto& c:cells)c/=double(w)*h*255;
    std::cout<<(preview?"preview":merged?"composite":"render")<<' '<<w<<'x'<<h<<' ';
    return cells;
}
}
int main(int argc,char** argv)try{
    if(argc!=3)return 2;
    auto reference=measure(argv[1]);
    auto layers=measure(argv[2]);
    double sum=0;
    for(unsigned k=0;k<layers.size();++k)sum+=std::abs(layers[k]-reference[k]);
    std::cout<<sum/layers.size()<<'\n';
    return 0;
}catch(const std::exception&){
    return 1;
}
