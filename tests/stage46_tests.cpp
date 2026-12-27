#include "heif_direct.hpp"
#include "hevc_picture_deblock.hpp"
#include "thumbnail_decode.hpp"
#include "decode_policy.hpp"
#include "deflate.hpp"
#include "png.hpp"
#include <iostream>
#include <stdexcept>
#include <algorithm>

namespace {
using namespace cpv;
void check(bool ok){if(!ok)throw std::runtime_error("stage 46 mismatch");}
void aperture(){
    Image src{36,26,{}};
    for(unsigned i=0;i<src.width*src.height*4;++i)src.pixels.push_back(std::uint8_t(i*13+i/7));
    for(unsigned turns=0;turns<4;++turns)for(unsigned axis=0;axis<2;++axis){
        HeifValue crop=HeifAperture{30,1,22,1,-1,1,2,1};
        HeifValue r=HeifRotation{std::uint8_t(turns)},m=HeifMirror{std::uint8_t(axis)};
        HeifValue next=HeifAperture{16,1,12,1,1,1,-2,1};
        HeifDirectProperties props;
        props.transforms={&crop,&r,&m,&next};
        const auto expected=apply_heif_transforms(src,props);
        auto window=take_heif_window(src.width,src.height,props);
        const auto actual=apply_heif_transforms(heif_crop_window(src,window),props);
        check(props.transforms.size()==2&&actual.pixels==expected.pixels&&actual.width==16&&actual.height==12);
    }
    HevcDeblockMap edges(32,32,8);
    edges.set_prediction_edge(8,8,true,1);
    edges.set_prediction_edge(8,8,false,2);
    check(edges.strength(8,8,true)==1&&edges.strength(8,8,false)==2);
    edges.set_prediction_edge(8,8,true,0);
    check(!edges.strength(8,8,true)&&edges.strength(8,8,false)==2);
}
using Bytes=std::vector<std::uint8_t>;
void big(Bytes& b,unsigned n){
    for(int k=24;k>=0;k-=8)b.push_back(std::uint8_t(n>>k));
}
void chunk(Bytes& b,const char* name,const Bytes& data){
    big(b,unsigned(data.size()));
    const auto start=b.size();
    b.insert(b.end(),name,name+4);b.insert(b.end(),data.begin(),data.end());
    big(b,image_crc32(std::span(b).subspan(start)));
}
void rows(unsigned step){
    // Force multiple slab handoffs, split matches, fractional strips and an
    // incomplete final batch. Predictor changes depend on the previous row.
    constexpr unsigned w=2049,h=1417;
    const auto pitch=1+w*step;
    Bytes raw(pitch*h);
    for(unsigned y=0;y<h;++y){
        auto* p=raw.data()+pitch*y;
        p[0]=std::uint8_t(y%5);
        for(unsigned x=1;x<pitch;++x)p[x]=std::uint8_t((x/47+3*y)*(x%step+1));
    }
    auto z=deflate::encode_zlib(raw,3,deflate::BlockMode::dynamic);
    Bytes png{137,80,78,71,13,10,26,10},head;
    big(head,w);big(head,h);
    head.insert(head.end(),{8,std::uint8_t(step==4?6:2),0,0,0});
    chunk(png,"IHDR",head);chunk(png,"IDAT",z);chunk(png,"IEND",{});
    auto photo=decode_png(png);
    auto displayed=decode_png_for_display(png);
    check(!displayed.partial&&photo.pixels==displayed.image.pixels);
    {
        ScopedDecodePolicy serial({true,true,false});
        auto reference=decode_png(png);
        check(photo.width==reference.width&&photo.height==reference.height&&
              photo.pixels==reference.pixels);
    }
    for(auto edge:{96u,128u,256u,512u,1024u}){
        auto a=decode_thumbnail(png,edge);
        ScopedDecodePolicy serial({true,true,false});
        auto b=decode_thumbnail(png,edge);
        check(a.info.path=="png-default-image"&&a.bitmap.width==edge&&a.bitmap.height==b.bitmap.height&&
              a.bitmap.has_alpha==b.bitmap.has_alpha&&a.bitmap.pixels==b.bitmap.pixels);
    }
    unsigned seen=0;
    bool failed=false;
    try{
        deflate::inflate_zlib_rows(z,pitch,h,[&](auto){if(++seen==117)throw 117;},true);
    }catch(int n){failed=n==117;}
    check(failed&&seen==117);
    z.back()^=1;failed=false;
    try{deflate::inflate_zlib_rows(z,pitch,h,[](auto){},true);}
    catch(const std::runtime_error&){failed=true;}
    check(failed);
}
}
int main()try{
    aperture();rows(3);rows(4);
    std::cout<<"HEIF clean apertures, boundary strengths and PNG strips PASS\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
