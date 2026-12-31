#include "decode_policy.hpp"
#include "deflate.hpp"
#include "jxl_transform.hpp"
#include "png.hpp"
#include "thumbnail_decode.hpp"
#include "tiff.hpp"
#include "tiff_fax.hpp"
#include "tiff_lzw.hpp"
#include <algorithm>
#include <cstring>
#include <iostream>
#include <stdexcept>

namespace {
using namespace cpv;
using Bytes=std::vector<std::uint8_t>;
void check(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
template<class F> void rejects(F fn){
    try{fn();}catch(const std::runtime_error&){return;}
    throw std::runtime_error("invalid input was accepted");
}

void apple(){
    Bytes b{137,80,78,71,13,10,26,10};
    auto word=[&](unsigned v){for(int i=24;i>=0;i-=8)b.push_back(std::uint8_t(v>>i));};
    auto chunk=[&](unsigned t,const Bytes& data){
        word(unsigned(data.size()));
        auto at=b.size();word(t);
        b.insert(b.end(),data.begin(),data.end());
        word(image_crc32(std::span(b).subspan(at)));
    };
    chunk(0x43674249,{0x40,0xa0,0x60,0x82});
    chunk(0x49484452,{0,0,1,44,0,0,1,0,8,6,0,0,0});
    Bytes raw;
    Image expected{300,256,{}};
    for(unsigned y=0;y<256;++y){
        raw.push_back(y?2:0);
        for(unsigned x=0;x<300;++x){
            if(x%3==0){
                raw.insert(raw.end(),{0,0,0,0});
                expected.pixels.insert(expected.pixels.end(),{0,0,0,0});
            }else{
                if(y)raw.insert(raw.end(),{0,0,0,0});
                else raw.insert(raw.end(),{10,50,100,128});
                expected.pixels.insert(expected.pixels.end(),{20,100,199,128});
            }
        }
    }
    auto stream=deflate::encode_zlib(raw);
    chunk(0x49444154,Bytes(stream.begin()+2,stream.begin()+4));
    chunk(0x49444154,Bytes(stream.begin()+4,stream.end()-4));
    chunk(0x49454e44,{});
    auto display=decode_png_for_display(b);
    check(!display.partial&&display.image.pixels==expected.pixels,"CgBI alpha, order or predictor history");
    for(unsigned edge:{96,128,256,512,1024}){
        auto thumb=decode_thumbnail(b,edge).bitmap;
        check(thumb.has_alpha&&thumb.pixels==make_thumbnail(expected,edge).pixels,"CgBI thumbnail");
    }
    b[16]^=1;
    rejects([&]{decode_png_for_display(b);});
    rejects([&]{decode_thumbnail(b,96);});
}
Bytes strip(unsigned w,unsigned h,unsigned depth,unsigned compression,const Bytes& payload){
    Bytes b{'I','I',42,0,8,0,0,0,9,0};
    auto add=[&](unsigned v,unsigned n){
        for(unsigned i=0;i<n;++i)b.push_back(std::uint8_t(v>>(8*i)));
    };
    auto tag=[&](unsigned t,unsigned v,unsigned type=3){
        add(t,2);add(type,2);add(1,4);add(v,4);
    };
    tag(256,w,4);tag(257,h,4);tag(258,depth);tag(259,compression);tag(262,1);
    tag(273,122,4);tag(277,1);tag(278,h,4);tag(279,unsigned(payload.size()),4);
    add(0,4);
    b.insert(b.end(),payload.begin(),payload.end());
    return b;
}
void sparse(){
    Bytes data;
    unsigned pending=0,bits=0;
    auto code=[&](unsigned c){
        pending=(pending<<9)|c;bits+=9;
        while(bits>=8){bits-=8;data.push_back(std::uint8_t(pending>>bits));}
    };
    auto finish=[&]{code(257);if(bits)data.push_back(std::uint8_t(pending<<(8-bits)));};
    for(auto c:{256,1,258,0,258,260,0,7,256,0,258})code(c);
    finish();
    auto dense=decode_tiff_lzw(data,13);
    Bytes result(dense.size());
    for(auto v:sparse_tiff_lzw(data,dense.size()))result.at(v.offset)=v.value;
    check(result==dense,"LZW dictionary");
    rejects([&]{sparse_tiff_lzw(data,12);});
    rejects([&]{sparse_tiff_lzw(data,14);});
    rejects([&]{sparse_tiff_lzw(data,1ull+(1ull<<31));});
    data.clear();pending=bits=0;
    constexpr unsigned w=8192,h=8193;
    code(256);code(255);
    unsigned n=w*h-2;
    while(n){
        code(256);code(0);--n;
        for(unsigned len=2;len<=240&&len<=n;++len){
            code(256+len);n-=len;
        }
    }
    code(256);code(191);finish();
    auto tiff=strip(w,h,8,5,data);
    auto crop=decode_tiff_region(TiffInput(tiff),0,{w-2,h-1,2,1});
    check(crop.pixels==Bytes{0,0,0,255,191,191,191,255},"full resolution sparse crop");
    auto thumb=decode_thumbnail(tiff,256);
    check(thumb.info.path=="sparse-lzw-tiff"&&thumb.bitmap.width==256&&
          !thumb.bitmap.has_alpha,"sparse box filter");
    ThumbnailLimits tight;
    tight.source_pixels=4096;
    rejects([&]{decode_thumbnail(tiff,96,tight);});
    data.pop_back();
    rejects([&]{sparse_tiff_lzw(data,w*h);});
}
void fax(){
    // White run of 8, a missing line, then another independent white run.
    const Bytes lines{0x98,0,1,0,1,0x98,0,1};
    unsigned rows=3;std::vector<unsigned> missing;
    auto out=recover_tiff_fax(lines,8,rows,3,4,1,missing);
    check(rows==3&&out.size()==3&&missing==std::vector<unsigned>{1},"T.4 resync");
    rejects([&]{decode_tiff_fax(lines,8,3,3,4,1);});
    auto t=strip(4,1,4,32809,{0xc1,0x54});
    auto page=decode_tiff(t);
    check(page.pixels[0]==17&&page.pixels[4]==34&&page.pixels[8]==51&&page.pixels[12]==51,"ThunderScan");
    t.pop_back();rejects([&]{decode_tiff(t);});
}
void dct(){
    jxl::Grid dc(1);
    dc[0]={1.4f,0.7f,0.2f};
    for(unsigned count=1;count<=64;++count){
        jxl::List<float> block(64);
        for(unsigned i=1;i<count;++i)block[i]=float(int(i*213%41)-21)*.0371f;
        auto ref=block;
        jxl::inverse(block,0,1,dc,1,0);
        ScopedDecodePolicy plain({true,true});
        jxl::inverse(ref,0,1,dc,1,0);
        check(!std::memcmp(ref.data(),block.data(),64*sizeof(float)),"JPEG XL inverse order");
    }
}
}
int main(){
    try{dct();sparse();fax();apple();}
    catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
    std::cout<<"Stage 77 raster checks passed\n";
}
