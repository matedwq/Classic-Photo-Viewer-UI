#include "scene.hpp"
#include "thumbnail_decode.hpp"
#include "image_decode.hpp"
#include <fstream>
#include <iostream>
#include <iterator>
#include <algorithm>
int main(int argc,char **argv)try{
    if(argc!=2)return 2;
    std::ifstream input(argv[1],std::ios::binary);
    std::vector<uint8_t> b(std::istreambuf_iterator<char>(input),{});
    auto sc=cpv::parse_scene(b);
    if(sc.frames<2||sc.frames>32)return 3;
    auto first=sc.draw(0,0);
    if(first.pixels!=cpv::decode_image(b).pixels)return 4;
    // The shell expects premultiplied BGRA. Scene frames use straight BGRA.
    auto poster=first.pixels;
    for(size_t i=0;i<poster.size();i+=4)
        for(unsigned k=0;k<3;++k)
            poster[i+k]=std::uint8_t((poster[i+k]*poster[i+3]+127)/255);
    for(unsigned edge:{96,128,256,512,1024}){
        auto im=cpv::decode_thumbnail(b,edge).bitmap;
        if(!im.width||im.pixels.empty()||im.width>edge||im.height>edge||
            (edge>=std::max(first.width,first.height)&&poster!=im.pixels))return 5;
    }
    for(unsigned j=0;j<sc.frames;++j){
        if(sc.delay(j)!=40+j*30)return 6;
        auto im=sc.draw(j,0);
        std::cout.write(reinterpret_cast<const char*>(im.pixels.data()),im.pixels.size());
    }
}catch(std::exception& e){std::cerr<<e.what();return 1;}
