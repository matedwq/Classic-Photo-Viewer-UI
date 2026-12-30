#include "deflate.hpp"
#include "jpeg.hpp"
#include "raw_jpeg.hpp"
#include "thumbnail_decode.hpp"
#include "thumbnail_rows.hpp"
#include "thumbnail_test_fixtures.hpp"
#include "tiff.hpp"
#include <array>
#include <cstdio>
#include <stdexcept>
#if defined(__APPLE__)
#include "../ports/macos-arm64/media.hpp"
#endif

namespace {
using namespace cpv;
using namespace thumbnail_fixture;
void expect(bool ok,const char* reason){if(!ok)throw std::runtime_error(reason);}
template<class F> void reject(F fn){
    try{fn();}
    catch(const std::exception&){return;}
    throw std::runtime_error("Accepted invalid raster");
}
Bytes predictive(unsigned depth){
    Bytes b{255,216};
    Bytes dc(18);dc[1]=1;marker(b,196,dc);
    marker(b,195,Bytes{std::uint8_t(depth),0,2,0,2,1,1,17,0});
    marker(b,218,Bytes{1,1,0,1,0,0});
    b.insert(b.end(),{15,255,217});
    return b;
}
Bytes gray(unsigned depth,unsigned coding,const Bytes& data){
    // Two by two, a single strip. The table has no out-of-line fields.
    Bytes b(8+2+9*12+4);b[0]=b[1]='I';le(b,2,42,2);le(b,4,8);le(b,8,9,2);
    unsigned pos=10;
    auto tag=[&](unsigned id,unsigned value,unsigned type=3){
        le(b,pos,id,2);le(b,pos+2,type,2);le(b,pos+4,1);le(b,pos+8,value);pos+=12;
    };
    tag(256,2);tag(257,2);tag(258,depth);tag(259,coding);tag(262,1);
    tag(273,unsigned(b.size()),4);tag(277,1);tag(278,2);tag(279,unsigned(data.size()),4);
    b.insert(b.end(),data.begin(),data.end());
    return b;
}
void rasters(){
    for(unsigned depth:{8u,12u,16u}){
        auto b=predictive(depth);
        auto decoded=decode_tiff(gray(depth,7,b));
        expect(decoded.width==2&&decoded.height==2&&decoded.pixels.size()==16,"SOF3 dimensions");
        for(unsigned k=0;k<16;++k)expect(decoded.pixels[k]==(k%4==3?255:128),"SOF3 precision");
        reject([&]{decode_tiff(gray(depth==8?16:8,7,b));});
        b.insert(b.end(),{3,9,255,0});
        reject([&]{raw::lossless_jpeg(b,2,2,depth);});
        if(depth==8)expect(decode_jpeg_for_display(b).image.pixels==decoded.pixels,"SOF3 display trailer");
    }
    auto stream=deflate::encode_zlib(Bytes{0,64,128,255});
    auto image=decode_tiff(gray(8,50013,stream));
    expect(image.pixels==Bytes{0,0,0,255,64,64,64,255,128,128,128,255,255,255,255,255},"Legacy ZIP");
    stream.back()^=1;
    reject([&]{decode_tiff(gray(8,50013,stream));});
    auto plain=jpeg(47,21);
    auto unavailable=jpeg_exif(plain,0,jpeg(11,13));
    for(unsigned edge:{96u,128u,256u,512u,1024u}){
        const auto expected=decode_thumbnail(plain,edge).bitmap;
        auto actual=decode_thumbnail(unavailable,edge).bitmap;
        expect(actual.width==expected.width&&actual.height==expected.height&&
               actual.pixels==expected.pixels,"Missing EXIF orientation");
    }
    reject([&]{decode_thumbnail(jpeg_exif(plain,9),32);});
}
void bands(){
    constexpr unsigned w=735,h=580;
    Bytes data(w*h*4,255);
    for(unsigned y=0;y<h;++y)for(unsigned x=0;x<w;++x){
        auto k=4*(y*w+x);data[k]=std::uint8_t(x);
        if(y>99&&y<515)data[k+3]=std::uint8_t(x/4);
        if((y==159||y==512)&&x==w-1)data[k+2]=0;
    }
    for(bool flip:{false,true}){
        ThumbnailRows baseline(w,h,128,{}, {},flip);
        for(unsigned y=0;y<h;++y)baseline.append<4,true>(std::span(data).subspan(y*w*4,w*4));
        auto ref=baseline.finish();
        ThumbnailRows fast(w,h,128,{}, {},flip);
#ifdef CPV_ARM64
        expect(fast.try_bgra(data),"Parallel BGRA dispatch");
#else
        fast.batch<4,true>(data,w*4,h);
#endif
        auto out=fast.finish();
        expect(out.has_alpha==ref.has_alpha&&out.pixels==ref.pixels,"BGRA boundary row or flip");
    }
    // Cross many history windows and end on a short final match.
    Bytes scan(2049*129,0);
    for(unsigned k=2049;k<scan.size();k+=8192)scan[k]=std::uint8_t(k/8192);
    auto z=deflate::encode_zlib(scan);
    Bytes result;
    deflate::inflate_zlib_rows(z,2049,129,[&](auto row){result.insert(result.end(),row.begin(),row.end());});
    expect(result==scan,"Periodic scanline match");
}
#ifdef __APPLE__
void quicklook(){
    auto path=std::filesystem::temp_directory_path()/("cpv-rows-"+std::to_string(getpid())+".png");
    Bytes header;be(header,256);be(header,256);header.insert(header.end(),{8,6,0,0,0});
    Bytes raw(1025*256,255);
    for(unsigned row=0;row<256;++row)raw[1025*row]=0;
    for(unsigned value:{16u,32u,48u,16u,48u,32u}){
        for(unsigned row=171;row<182;++row)raw[1025*row+1]=std::uint8_t(value);
        Bytes b{137,80,78,71,13,10,26,10};
        chunk(b,"IHDR",header);
        chunk(b,"IDAT",deflate::encode_zlib(raw,1,deflate::BlockMode::stored));
        chunk(b,"IEND",{});
        std::ofstream f(path,std::ios::binary);
        f.write(reinterpret_cast<const char*>(b.data()),std::streamsize(b.size()));f.close();
        expect(bool(f),"Temporary PNG");
        auto out=mac::thumbnail(path,256);
        expect(out.pixels==decode_thumbnail(b,256).bitmap.pixels,"Same-length Quick Look edits");
    }
    std::filesystem::remove(path);
}
#endif
}
int main()try{
    rasters();bands();
#ifdef __APPLE__
    quicklook();
#endif
    return 0;
}catch(const std::exception& e){std::fprintf(stderr,"%s\n",e.what());return 1;}
