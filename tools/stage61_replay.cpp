// A local sample is passed by path. No network access or player SDK.
#include "scene.hpp"
#include "thumbnail_decode.hpp"
#include <fstream>
#include <iostream>
#include <algorithm>
#include <iterator>
#include <chrono>
int main(int argc,char** argv){
    unsigned failed=0;
    for(int j=1;j<argc;++j){
        std::ifstream in(argv[j],std::ios::binary);
        std::vector<std::uint8_t> b{std::istreambuf_iterator<char>(in),{}};
        std::cout<<argv[j]<<" ";
        try{
            auto start=std::chrono::steady_clock::now();
            auto thumb=cpv::decode_thumbnail(b,192);
            auto elapsed=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
            auto visible=[](auto& im){
                for(size_t k=3;k<im.pixels.size();k+=4)if(im.pixels[k])return true;
                return false;
            };
            auto scene=cpv::parse_scene(b);
            if(thumb.bitmap.pixels.empty()||std::max(thumb.bitmap.width,thumb.bitmap.height)>192||
               !scene.frames||scene.info.format!="SVGA"||!visible(thumb.bitmap))throw std::runtime_error("poster");
            std::cout<<scene.frames<<" "<<scene.info.width<<"x"<<scene.info.height<<" "<<elapsed;
            std::uint64_t digest=14695981039346656037ull;
            for(unsigned i:{0u,scene.frames/2,scene.frames-1,0u}){
                auto im=scene.draw(i,0);
                if(im.width!=scene.info.width||im.height!=scene.info.height||!scene.delay(i))
                    throw std::runtime_error("geometry");
                for(auto c:im.pixels)digest=(digest^c)*1099511628211ull;
            }
            std::cout<<" "<<digest<<" OK"<<std::endl;
        }catch(const std::exception& e){
            ++failed;
            std::cout<<" FAILED "<<e.what()<<std::endl;
        }
    }
    return failed?1:0;
}
