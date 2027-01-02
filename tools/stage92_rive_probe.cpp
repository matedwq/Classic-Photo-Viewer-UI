// The input names are SHA-256 fingerprints, never source paths. Probe a
// complete first frame, an independent shell thumbnail and two later times.
#include "scene.hpp"
#include "thumbnail_decode.hpp"
#include <chrono>
#include <fstream>
#include <iostream>
#include <iterator>

namespace {
template<class T> void inspect(const T& image,std::uint64_t& hash,bool& visible,bool& detail){
    if(!image.width||!image.height||image.pixels.size()!=std::uint64_t(image.width)*image.height*4)
        throw std::runtime_error("Raster size");
    for(size_t i=0;i<image.pixels.size();i+=4){
        visible|=image.pixels[i+3]!=0;
        for(unsigned c=0;c<4;++c){
            hash=hash*131+image.pixels[i+c];
            if(image.pixels[c]!=image.pixels[i+c]&&(c==3||image.pixels[i+3]))detail=true;
        }
    }
}
}
int main(int n,char** args){
    using namespace cpv;
    using Clock=std::chrono::steady_clock;
    for(int i=1;i<n;++i){
        std::ifstream file(args[i],std::ios::binary);
        std::vector<unsigned char> bytes{std::istreambuf_iterator<char>(file),{}};
        auto micros=[](auto start){return std::chrono::duration<double,std::micro>(Clock::now()-start).count();};
        bool visible=false,details=false,thumbVisible=false,thumbDetail=false,changed=false;
        unsigned frames=0,w=0,h=0;
        std::uint64_t hash=0,thumb=0;
        double fullTime=0,thumbTime=0;
        try{
            auto start=Clock::now();
            auto s=parse_scene(bytes);
            auto im=s.draw(0,0);
            fullTime=micros(start);
            inspect(im,hash,visible,details);
            w=im.width;h=im.height;frames=s.frames;
            if(frames>1){
                for(unsigned f:{frames/2,frames-1})if(im.pixels!=s.draw(f,0).pixels){changed=true;break;}
            }
        }catch(const std::exception&){}
        try{
            auto start=Clock::now();
            auto t=decode_thumbnail(bytes,256);
            thumbTime=micros(start);
            inspect(t.bitmap,thumb,thumbVisible,thumbDetail);
        }catch(const std::exception&){}
        std::cout<<args[i]<<" "<<w<<" "<<h<<" "<<frames<<" "<<hash<<" "<<visible<<" "<<details<<" "<<changed
            <<" "<<thumb<<" "<<thumbVisible<<" "<<thumbDetail<<" "<<fullTime<<" "<<thumbTime<<std::endl;
    }
}
