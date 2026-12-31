// Native, offline plane replay. No patient, camera or specimen metadata is emitted.
// Supply a seekable file on stdin. "stack" exercises the file-backed ND2/LIF path.
#include "image_decode.hpp"
#include "scientific.hpp"
#include "thumbnail_core.hpp"
#include <algorithm>
#include <array>
#include <cstring>
#include <iostream>
#include <stdexcept>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

namespace {
using namespace cpv;
struct Result {
    std::uint64_t value=0;
    unsigned count=0;
    template<class T> void record(unsigned page,const T& im,unsigned edge){
        if(!im.width||!im.height||im.pixels.size()!=4ull*im.width*im.height||
           (edge&&std::max(im.width,im.height)>edge))throw std::runtime_error("Invalid dimensions");
        std::uint64_t h=0;
        for(auto v:im.pixels)h=h*131+v;
        value=(((value*131+page)*131+im.width)*131+im.height)*131+h;
        ++count;
    }
};
void read(void*,std::uint64_t pos,std::span<std::uint8_t> out){
    std::cin.seekg(std::streamoff(pos));
    if(!std::cin.read(reinterpret_cast<char*>(out.data()),std::streamsize(out.size())))
        throw std::runtime_error("Short read");
}
}
int main(int argc,char**argv)try{
#ifdef _WIN32
    _setmode(_fileno(stdin),_O_BINARY);
#endif
    std::ios::sync_with_stdio(false);
    std::cin.seekg(0,std::ios::end);
    auto len=std::cin.tellg();
    if(len<=0||std::uint64_t(len)>(4ull<<30))return 2;
    bool stack=argc>1&&!std::strcmp(argv[1],"stack");
    std::vector<std::uint8_t> b;
    TiffInput source(std::uint64_t(len),nullptr,&read);
    Scene scene;
    if(stack)scene=science::parse(source);
    else{
        if(std::uint64_t(len)>science::xisf_limit)return 2;
        b.resize(std::size_t(len));
        read(nullptr,0,b);
        if(collection_signature(b)||science::signature(b)||scene_signature(b)){
            scene=parse_scene(b);
        }else if(!tiff_format(TiffInput(b)).empty()){
            auto pages=tiff_pages(TiffInput(b));
            scene.pages=unsigned(pages.size());
            scene.draw=[&b,pages=std::move(pages)](unsigned i,unsigned edge){
                auto& p=pages.at(i);
                auto level=edge?tiff_level(p,edge):p.full;
                return decode_tiff_region(TiffInput(b),level.offset);
            };
        }else scene.draw=[&b](unsigned,unsigned){return decode_image(b);};
    }
    if(!scene.pages||!scene.draw)return 2;
    std::array<Result,6> result{};
    constexpr unsigned edges[]={0,96,128,256,512,1024};
    unsigned complete=0;
    for(unsigned i=0;i<scene.pages;++i){
        unsigned seen=0;
        for(unsigned k=0;k<std::size(edges);++k)try{
            auto im=scene.draw(i,edges[k]);
            if(k==0)result[k].record(i,im,0);
            else result[k].record(i,finish_thumbnail(std::move(im),edges[k],1,{},{}),edges[k]);
            ++seen;
        }catch(const std::exception&){}
        if(seen==std::size(edges))++complete;
    }
    std::cout<<scene.pages<<' '<<complete;
    for(auto r:result)std::cout<<' '<<r.count<<' '<<r.value;
    std::cout<<'\n';
    return 0;
}catch(const cpv::science::NoDicomPixels&){
    return 3;
}catch(const std::exception& e){
    std::cerr<<e.what()<<'\n';
    return 1;
}
