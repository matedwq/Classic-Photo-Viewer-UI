#include "artwork_test_zip.hpp"
#include "camera_raw.hpp"
#include "dng.hpp"
#include "raw.hpp"
#include "tiff.hpp"
#include <iostream>
#include <stdexcept>
namespace {
using namespace cpv;
void check(bool ok){
    if(!ok)throw std::runtime_error("stage 59 camera regression");
}
template<class F> void reject(F fn){
    try{fn();}catch(const std::runtime_error&){return;}
    check(false);
}
Bytes make_float(unsigned depth,unsigned pred,bool invalid=false){
    constexpr unsigned w=24,h=16,fields=17;
    Bytes b{'I','I',42,0,8,0,0,0},encoded;
    const unsigned planes=depth/8,step=pred==34895?4:pred==34894?2:1;
    for(unsigned y=0;y<h;++y){
        Bytes row(w*planes);
        for(unsigned x=0;x<w;++x){
            unsigned v=(x+y)%3==0?(depth==16?0x3e00:depth==24?0x3f8000:0x3fc00000):
                       (x+y)%3==1?1u:(depth==16?0xc000:depth==24?0xc00000:0xc0000000);
            if(invalid&&x==w-1&&y==h-1)v=depth==16?0x7c00:depth==24?0x7f0000:0x7f800000;
            if(pred==1)le(row,x*planes,v,planes);
            else for(unsigned j=0;j<planes;++j)
                row[x+w*j]=std::uint8_t(v>>(8*(planes-j-1)));
        }
        if(pred!=1)for(unsigned i=w*planes;i-->step;)row[i]=std::uint8_t(row[i]-row[i-step]);
        add(encoded,row);
    }
    if(pred!=1)encoded=deflate::encode_zlib(encoded);
    word(b,fields,2);
    auto tag=[&](unsigned id,unsigned v,unsigned type=4,unsigned n=1){
        word(b,id,2);word(b,type,2);word(b,n);word(b,v);
    };
    tag(254,0,9);tag(256,w);tag(257,h);tag(258,depth,3);tag(259,pred==1?1:8,3);tag(262,32803,3);
    tag(273,14+fields*12);tag(277,1,3);tag(278,h);tag(279,unsigned(encoded.size()));
    tag(317,pred,3);tag(339,3,3);tag(33421,0x20002,3,2);tag(33422,0x02010100,1,4);
    tag(50706,0x401,1,4);tag(50714,0);tag(50717,2);word(b,0);
    add(b,encoded);return b;
}
void floating(){
    for(unsigned depth:{16,24,32}){
        for(unsigned pred:{1,3,34894,34895}){
            auto b=make_float(depth,pred);
            auto s=raw::unpack_dng(b);
            check(s.samples.empty()&&s.floating.size()==24*16);
            const float small=depth==16?0x1p-24f:depth==24?0x1p-78f:0x1p-149f;
            for(unsigned i=0;i<s.floating.size();++i){
                auto k=(i%24+i/24)%3;
                check(s.floating[i]==(k==0?1.5f:k==1?small:-2.f));
            }
            check(decode_dng(b).width==24&&reduced_dng(b,8).height==5);
            reject([&]{raw::unpack_dng(make_float(depth,pred,true));});
            b.pop_back();reject([&]{raw::unpack_dng(b);});
        }
        reject([&]{raw::unpack_dng(make_float(depth,2));});
    }
}
void preview_range(unsigned size,bool fits){
    // Borrow only the front directory. Oversized preview locations
    // are checked against the backing file before any read is issued.
    constexpr unsigned start=1u<<20;
    Bytes b{'I','I',42,0,8,0,0,0};
    auto tag=[&](unsigned id,unsigned v,unsigned type=4,unsigned n=1){
        word(b,id,2);word(b,type,2);word(b,n);word(b,v);
    };
    auto jpeg=[&](unsigned w,unsigned h,unsigned off,unsigned bytes){
        tag(256,w);tag(257,h);tag(259,7,3);tag(262,6,3);
        tag(273,off);tag(278,h);tag(279,bytes);
    };
    word(b,9,2);jpeg(640,480,1024,33021);
    tag(330,8+6+9*12);tag(50706,0x401,1,4);word(b,0);
    word(b,7,2);jpeg(9520,6328,start,size);word(b,0);
    check(camera_preview_range(b,start+size,256).offset==1024);
    check(camera_preview_range(b,start+size,512).offset==1024);
    check(camera_preview_range(b,start+size,1024).offset==(fits?start:1024));
    check(camera_preview_range(b,start+size-1,1024).offset==1024);
}
void strips(){
    constexpr unsigned w=32,h=24,n=15,offset=14+12*n;
    Bytes b{'I','I',42,0,8,0,0,0};
    word(b,n,2);
    auto tag=[&](unsigned id,unsigned v,unsigned type=4,unsigned count=1){
        word(b,id,2);word(b,type,2);word(b,count);word(b,v);
    };
    tag(256,w);tag(257,h);tag(258,16,3);tag(259,1,3);tag(262,32803,3);
    tag(273,offset,4,h);tag(274,6,3);tag(277,1,3);tag(278,1);tag(279,offset+h*4,4,h);
    tag(33421,0x20002,3,2);tag(33422,0x02010100,1,4);tag(50706,0x401,1,4);
    tag(50714,2);tag(50717,4095);word(b,0);
    for(unsigned i=0;i<h;++i)word(b,offset+h*8+2*w*i);
    for(unsigned i=0;i<h;++i)word(b,2*w);
    for(unsigned i=0;i<w*h;++i)word(b,(i*31)&4095,2);
    TiffInput src(b.size(),&b,[](void* p,std::uint64_t at,std::span<std::uint8_t> out){
        auto& data=*static_cast<Bytes*>(p);
        check(at+out.size()<=data.size());
        std::copy_n(data.data()+at,out.size(),out.begin());
    });
    DngInfo info;
    auto small=strip_dng_thumbnail(src,b,8,info);
    check(small.width==6&&small.height==8&&small.pixels==reduced_dng(b,8).pixels);
    le(b,offset+4,0);reject([&]{strip_dng_thumbnail(src,b,8,info);});
    reject([&]{unpack_sony_arq(src);});
    b.resize(256*1024);
    src.length=340873216;
    reject([&]{unpack_sony_arq(src);});
}
}
int main(){
    try{
        floating();
        strips();
        preview_range(28u<<20,true);
        preview_range(39010836,true); // Sigma fp L, 9520 x 6328
        preview_range(40u<<20,true);
        preview_range((40u<<20)+1,false);
    }
    catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
