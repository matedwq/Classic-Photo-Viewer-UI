// One immutable file per process. Report the native viewer and animation,
// then compare both thumbnail interfaces at every requested edge.
#include "gif_playback.hpp"
#include "webp_playback.hpp"
#include "webp_container.hpp"
#include "photo_detail.hpp"
#include "png.hpp"
#include "tiff.hpp"
#include "image_decode.hpp"
#include "apng_playback.hpp"
#include "scene.hpp"
#include "thumbnail_decode.hpp"
#include <chrono>
#include <cstring>
#include <algorithm>
#include <array>
#include <cstdio>
#include <iterator>
#include <stdexcept>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
#include <iostream>
#include <optional>
#include <string>
namespace {
using namespace cpv;
struct Stream final : ThumbnailInputStream {
    SceneBytes b;
    std::size_t pos{}, bytes{};
    bool length(std::uint64_t &n) override {
        n = b.size();
        return true;
    }
    void rewind() override { pos = 0; }
    bool seek(std::uint64_t x) override {
        if (x > b.size())
            return false;
        pos = x;
        return true;
    }
    ThumbnailReadResult read(std::span<std::uint8_t> dst) override {
        auto n = std::min(b.size() - pos, dst.size());
        if (n)
            std::memcpy(dst.data(), b.data() + pos, n);
        pos += n;
        bytes += n;
        return {n, pos == b.size()};
    }
};
template <class T> auto hash(const T &image) {
    if (!image.width || !image.height || image.pixels.size() != std::size_t(image.width) * image.height * 4)
        throw std::runtime_error("geometry");
    std::uint64_t sum = 0;
    for (auto x : image.pixels)
        sum = sum * 131 + x;
    return sum;
}
} // namespace

template<class I> std::string digest(const I& im){
    return std::to_string(im.width)+"x"+std::to_string(im.height)+"/"+std::to_string(hash(im));
}
int main(){
    using namespace cpv;
#ifdef _WIN32
    _setmode(_fileno(stdin),_O_BINARY);
#endif
    std::vector<std::uint8_t> b;
    std::array<std::uint8_t,65536> block;
    while(auto n=std::fread(block.data(),1,block.size(),stdin)){
        if(b.size()+n>(256u<<20))return 2;
        b.insert(b.end(),block.begin(),block.begin()+n);
    }
    if(b.empty()||std::ferror(stdin))return 2;
    bool partial=false,preview=false;
    std::string display="-",motion="-",source="raster";
    auto animate=[&](auto&& p){
        display=digest(p.image());
        std::uint64_t sum=0,count=0;
        do{
            if(p.index()!=count||count>=100000)throw std::runtime_error("animation index");
            sum=(sum*131+hash(p.image()))*131+p.delay_ms();
            ++count;
        }while(p.advance()&&p.index()!=0);
        if(count>1)motion=(partial?"PARTIAL/":"ANIMATED/")+std::to_string(count)+"/"+std::to_string(sum);
        source="frame";
    };
    try{
        std::shared_ptr<const PhotoDetail> detail;
        if(b.size()>=2&&b[0]==255&&b[1]==216){
            auto data=b;
            auto j=open_jpeg_view(data,detail);
            partial=j.partial;
            preview=bool(detail);
            display=digest(j.image);
        }else if(has_apng_control(b)){
            try{animate(ApngPlayback(prepare_apng_viewer(b,partial)));}
            catch(const std::runtime_error&){
                display=digest(decode_apng_default(b));motion="POSTER";source="poster";
            }
        }else if(has_png_signature(b)){
            auto data=b;
            auto png=open_png_view(data,detail);
            preview=bool(detail);
            partial=png.partial;
            display=digest(png.image);
        }else if(b.size()>=3&&!std::memcmp(b.data(),"GIF",3)){
            animate(GifPlayback(prepare_gif_viewer(b,partial)));
        }else if(has_webp_signature(b)&&parse_webp_for_display(b,true).animated){
            auto w=prepare_webp_viewer(std::vector<std::uint8_t>(b));
            partial=w.partial;
            animate(WebpPlayback(std::move(w)));
        }else{
            auto im=decode_for_viewer(b,preview,nullptr,&partial);
            if(b.size()>4&&(b[0]=='I'||b[0]=='M')&&!partial){
                auto f=tiff_pages(TiffInput(b),true).front().full;
                if(std::max(im.width,im.height)<std::max(f.width,f.height)){
                    preview=true;
                    source="overview";
                }
            }
            display=digest(im);
        }
    }catch(const std::exception& e){
        std::cerr<<e.what()<<"\n";
        if(display!="-")motion="POSTER";
    }
    std::cout<<(display=="-"?"UNSUPPORTED":partial?"PARTIAL":preview?"PREVIEW":motion=="POSTER"?"POSTER":"FULL")
             <<'\t'<<(display=="-"?"-":source)<<'\t'<<display<<'\t'<<motion;
    for(unsigned edge:{96,128,256,512,1024}){
        Stream stream;
        stream.b=b;
        std::optional<DecodedThumbnail> memory;
        try{memory=decode_thumbnail(b,edge);}catch(const std::exception&){}
        try{
            auto result=decode_thumbnail_stream(stream,edge);
            const auto& im=result.bitmap;
            if(std::max(im.width,im.height)>edge)return 2;
            if(!memory||memory->bitmap.width!=im.width||memory->bitmap.height!=im.height||
               memory->bitmap.pixels!=im.pixels)return 3;
            std::cout<<'\t'<<result.info.path<<'/'<<digest(im);
        }catch(const std::exception& e){
            if(memory)return 3;
            std::cout<<"\t-";
            std::cerr<<edge<<" "<<e.what()<<"\n";
        }
    }
    std::cout<<'\n';
}
