#include "artwork_test_zip.hpp"
#include "benchmark_encode.hpp"
#include "camera_raw.hpp"
#include "animation_rows.hpp"
#include "thumbnail_rows.hpp"
#include "decode_policy.hpp"
#include "dng.hpp"
#include "gif.hpp"
#include "thumbnail_decode.hpp"
#include "tiff.hpp"
#include <cstring>
#include <iostream>
#include <source_location>

namespace {
using namespace cpv;
void check(bool ok,std::source_location at=std::source_location::current()){
    if(!ok)throw std::runtime_error("Stage 79 check at line "+std::to_string(at.line()));
}
template<class F> void reject(F f){
    try{f();}catch(const std::runtime_error&){return;}
    check(false);
}
struct Tiff {
    Bytes b{'I','I',42,0,8,0,0,0};
    void tag(unsigned key,unsigned value,unsigned type=4,unsigned n=1){
        word(b,key,2);word(b,type,2);word(b,n);word(b,value);
    }
};
struct Stream:ThumbnailInputStream{
    const Bytes& b;
    std::size_t offset{},bytes{};
    explicit Stream(const Bytes& data):b(data){}
    bool length(std::uint64_t& n)override{n=b.size();return true;}
    void rewind()override{offset=0;}
    bool seek(std::uint64_t pos)override{if(pos>b.size())return false;offset=pos;return true;}
    ThumbnailReadResult read(std::span<std::uint8_t> dst)override{
        auto n=std::min(b.size()-offset,dst.size());
        std::copy_n(b.data()+offset,n,dst.data());
        bytes+=n;offset+=n;
        return {n,offset==b.size()};
    }
};
void compare(const Bytes& b,unsigned edge,std::string_view path){
    Stream stream(b);
    auto a=decode_thumbnail(b,edge);
    auto f=decode_thumbnail_stream(stream,edge);
    check(a.info.path==path&&f.info.path==path);
    check(a.bitmap.width==f.bitmap.width&&a.bitmap.height==f.bitmap.height);
    check(a.bitmap.pixels==f.bitmap.pixels&&a.bitmap.has_alpha==f.bitmap.has_alpha);
    check(a.info.source_width==f.info.source_width&&a.info.source_height==f.info.source_height);
    check(stream.bytes<b.size()/2);
}
void preview(){
    constexpr unsigned w=1024,h=768,start=2u<<20;
    auto jpeg=bench::encode::jpeg({512,384,bench::Scene::landscape,{}},false);
    for(bool tail:{false,true}){
        Tiff t;auto& b=t.b;
        word(b,11,2);
        t.tag(254,1);t.tag(256,512);t.tag(257,384);t.tag(259,7);t.tag(262,6);
        t.tag(273,4096);t.tag(274,6);t.tag(278,384);t.tag(279,unsigned(jpeg.size()));
        t.tag(330,256);t.tag(50706,0x401,1,4);word(b,0);
        b.resize(256);word(b,10,2);
        t.tag(256,w);t.tag(257,h);t.tag(258,16,3);t.tag(259,1);t.tag(262,34892);
        t.tag(273,start);t.tag(277,1);t.tag(278,h);t.tag(279,2*w*h);
        t.tag(52525,1u<<19,7,1200000);word(b,0);
        b.resize(4096);b.insert(b.end(),jpeg.begin(),jpeg.end());
        b.resize(start+2*w*h);
        if(tail){
            auto root=Bytes(b.begin()+8,b.begin()+256);
            le(b,4,unsigned(b.size()));b.insert(b.end(),root.begin(),root.end());
            std::fill(b.begin()+8,b.begin()+256,0);
        }
        compare(b,256,"dng-jpeg-preview");
        le(b,258+8*12+8,0xffffffff);
        reject([&]{dng_info(b);});
        TiffInput source(b.size(),&b,[](void* ctx,std::uint64_t at,std::span<std::uint8_t> dst){
            const auto& src=*static_cast<Bytes*>(ctx);
            check(at<=src.size()&&dst.size()<=src.size()-at);
            std::copy_n(src.data()+at,dst.size(),dst.data());
        });
        reject([&]{dng_preview_index(source,std::span(b).first(4096));});
    }
}
void monochrome(){
    Tiff t;auto& b=t.b;
    word(b,11,2);
    t.tag(256,8);t.tag(257,8);t.tag(258,16,3);t.tag(259,1);t.tag(262,34892);
    t.tag(273,512);t.tag(277,1);t.tag(278,8);t.tag(279,128);
    t.tag(50706,0x401,1,4);t.tag(51008,256,7,28);word(b,0);
    b.resize(256);
    for(unsigned v:{1u,4u,0x1030000u,0u,8u,0u,2u})be(b,v);
    b.resize(512);
    for(unsigned j=0;j<64;++j)word(b,j==0||j==10||j==11?0:300+j,2);
    auto s=raw::unpack_dng(b);
    check(s.samples[0]==305&&s.samples[10]==310&&s.samples[11]==311);
    b[283]=4;
    reject([&]{raw::unpack_dng(b);});
}
void wavelet(){
    // A 27 MP directory and an eighth-scale reconstruction. The skipped
    // detail payloads are placeholders, never used for full-image testing.
    constexpr unsigned w=5568,h=4872;
    Tiff t;auto& b=t.b;
    word(b,16,2);
    t.tag(256,w);t.tag(257,h);t.tag(258,16,3);t.tag(259,9);t.tag(262,32803);
    t.tag(277,1);t.tag(322,w);t.tag(323,h);t.tag(324,4096);t.tag(325,1);
    t.tag(33421,0x20002,3,2);t.tag(33422,0x02010100,1,4);
    t.tag(50706,0x401,1,4);t.tag(50708,256,2,12);t.tag(50717,16383);
    t.tag(50714,0);word(b,0);
    b.resize(256);for(char c:"GoPro TEST1")b.push_back(c);
    b.resize(4096);be(b,0x56432d35);
    auto tag=[&](unsigned t,unsigned v){be(b,(t<<16)|v);};
    tag(12,4);tag(20,w);tag(21,h);tag(84,4);tag(102,12);tag(109,0x2800);
    unsigned last=0;
    for(unsigned c=0;c<4;++c){
        tag(62,c);
        for(unsigned i=0;i<10;++i){
            last=unsigned(b.size());tag(48,i);
            const unsigned words=i?12000u:(((w+15)/16)*((h+15)/16)+1)/2;
            be(b,0x60000000u|words);
            if(i)b.resize(b.size()+4*words);
            else for(unsigned p=0;p<words;++p)be(b,0x08000800);
        }
    }
    le(b,10+9*12+8,unsigned(b.size()-4096));
    compare(b,256,"gpr-wavelet");
    b[last+3]=8;reject([&]{reduced_dng(b,256);});
    b[last+3]=9;b.pop_back();reject([&]{reduced_dng(b,256);});
}
void halves(){
    unsigned state=11;
    for(unsigned w:{512u,514u,518u,522u}){
        Image source{w,338,Bytes(w*338*4)};
        for(auto& b:source.pixels){state=state*1664525u+1013904223u;b=std::uint8_t(state>>24);}
        for(unsigned alpha:{0u,1u,254u,255u,256u}){
            auto input=source;
            if(alpha<256)for(unsigned j=3;j<input.pixels.size();j+=4)input.pixels[j]=std::uint8_t(alpha);
            for(unsigned o=1;o<=8;++o){
                auto a=make_thumbnail(input,w/2,o);
                ScopedDecodePolicy scalar({true,true});
                auto b=make_thumbnail(input,w/2,o);
                check(a.pixels==b.pixels&&a.has_alpha==b.has_alpha);
            }
        }
    }
}
void packed(){
    // Cross a run boundary between the top and bottom row of a box.
    constexpr unsigned w=514,h=338;
    Image input{w,h,Bytes(w*h*4)};
    for(unsigned y=0;y<h;++y)for(unsigned i=0;i<w*4;++i)
        input.pixels[y*w*4+i]=std::uint8_t(i*(i%17)+17*(y/9));
    auto expected=[&]{
        ScopedDecodePolicy serial({true,true});
        return make_thumbnail(input,w/2);
    }();
    AnimationRows runs;
    check(runs.pack(input));
    ThumbnailRows rows(w,h,w/2,{},{});
    rows.poster(runs);
    auto a=rows.finish();
    check(a.pixels==expected.pixels&&a.has_alpha==expected.has_alpha);
}
void gif(){
    auto g=bench::encode::make(13);
    auto a=decode_thumbnail(g,256);
    check(a.info.path=="gif-first-frame");
    ScopedDecodePolicy scalar({true,true});
    check(a.bitmap.pixels==decode_thumbnail(g,256).bitmap.pixels);
}
}
int main()try{
    preview();monochrome();wavelet();halves();packed();gif();
    std::cout<<"DNG indices, monochrome sites, GPR bands, thumbnail alpha and GIF passed\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
