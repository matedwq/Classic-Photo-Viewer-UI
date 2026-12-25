#include "benchmark_encode.hpp"
#include "heif_direct.hpp"
#include "thumbnail_decode.hpp"
#include "thumbnail_rows.hpp"
#include <algorithm>
#include <cstring>
#include <iostream>
#include <stdexcept>

namespace {
using namespace cpv;
void check(bool v){
    if(!v)throw std::runtime_error("Stage 35 thumbnail comparison failed");
}
void compare(const ThumbnailBitmap& a,const ThumbnailBitmap& b){
    check(a.width==b.width&&a.height==b.height&&a.has_alpha==b.has_alpha&&a.pixels==b.pixels);
}

void area(){
    // Include the last tail column, the last row, and fractional boundaries.
    for(unsigned w:{1024,1025,1026,1027,1031}){
        Image im{w,769,{}};
        im.pixels.resize(std::size_t(w)*im.height*4);
        for(std::size_t i=0;i<im.pixels.size();++i)
            im.pixels[i]=i%4==3?255:std::uint8_t(i*37+i/13);
        for(auto position:{im.pixels.size(),im.pixels.size()-1,std::size_t(3),std::size_t(384*w*4+99)}){
            if(position<im.pixels.size())im.pixels[position]=3;
            for(unsigned edge:{5,96,193,256}){
                auto native=make_thumbnail(im,edge,6);
                ScopedDecodePolicy scalar({true,true});
                compare(native,make_thumbnail(im,edge,6));
            }
            if(position<im.pixels.size())im.pixels[position]=255;
        }
        for(std::size_t i=3;i<im.pixels.size();i+=4)im.pixels[i]=std::uint8_t((i/4)*43);
        for(unsigned edge:{4,17,128,192}){
            auto native=make_thumbnail(im,edge);
            ScopedDecodePolicy scalar({true,true});
            compare(native,make_thumbnail(im,edge));
        }
    }
}
void strips(){
    for(unsigned depth:{8,10})for(unsigned chroma:{0,1}){
        HevcVisiblePicture pic;
        pic.bit_depth=depth;pic.chroma=chroma;
        for(unsigned c=0;c<(chroma?3u:1u);++c){
            auto& p=pic.planes[c];
            p.width=c?514:1027;p.height=c?514:1027;
            p.samples.resize(p.width*p.height);
            for(unsigned i=0;i<p.samples.size();++i)
                p.samples[i]=std::uint16_t((i*37+i/p.width+3*c)% (1u<<depth));
        }
        auto& luma=pic.planes[0];
        HevcColorConfig cfg;cfg.matrix=1;cfg.location=1;
        auto ref=render_heif_srgb(pic,cfg,{},nullptr,1);
        ThumbnailRows rows(luma.width,luma.height,159,{},{},false,true);
        unsigned count=0;
        render_heif_srgb_strips(pic,cfg,{},nullptr,3,[&](const Image& band){
            check(band.width==luma.width&&count+band.height<=luma.height);
            check(std::equal(band.pixels.begin(),band.pixels.end(),ref.pixels.begin()+4*count*band.width));
            rows.batch<4,false>(band.pixels,4*band.width,band.height);
            count+=band.height;
        });
        check(count==luma.height);
        ScopedDecodePolicy scalar({true,true});
        compare(rows.finish(),make_thumbnail(ref,159));
    }
}
struct Stream final:ThumbnailInputStream{
    std::span<const std::uint8_t> bytes;
    std::size_t pos{},used{};
    void rewind()override{pos=0;}
    bool seek(std::uint64_t p)override{if(p>bytes.size())return false;pos=std::size_t(p);return true;}
    bool length(std::uint64_t& n)override{n=bytes.size();return true;}
    ThumbnailReadResult read(std::span<std::uint8_t> dest)override{
        auto n=std::min({dest.size(),bytes.size()-pos,std::size_t(293)});
        if(n)std::memcpy(dest.data(),bytes.data()+pos,n);
        pos+=n;used+=n;
        return {n,pos==bytes.size()};
    }
};
void poster(){
    auto bytes=bench::encode::make(15);
    Stream in;in.bytes=bytes;
    auto ref=decode_thumbnail(bytes,256);
    auto out=decode_thumbnail_stream(in,256);
    check(out.info.path=="apng-default-bounded"&&out.info.path==ref.info.path);
    check(in.used<bytes.size()/2);
    compare(out.bitmap,ref.bitmap);
}
}
int main(){
    area();strips();poster();
    std::cout<<"Stage 35 BGRA, HEVC strip and APNG poster equivalence PASS\n";
}
