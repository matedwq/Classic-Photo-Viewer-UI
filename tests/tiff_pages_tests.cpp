#include "tiff.hpp"
#include "thumbnail_decode.hpp"
#include <algorithm>
#include <array>
#include <cstring>
#include <iostream>
#include <stdexcept>

using namespace cpv;
using Bytes=std::vector<std::uint8_t>;
using U=std::uint64_t;
static void require(bool test){if(!test)throw std::runtime_error("TIFF page test");}
static void put(Bytes& b,U pos,U value,unsigned n=4){
    for(unsigned i=0;i<n;++i)b.at(pos+i)=std::uint8_t(value>>(8*i));
}
static void directory(Bytes& b,unsigned base,unsigned next,unsigned w,unsigned h,unsigned data,
                      unsigned orientation=1,unsigned reduced=0,unsigned sub=0){
    unsigned n=9+unsigned(sub!=0);
    put(b,base,n,2);
    unsigned p=base+2;
    auto tag=[&](unsigned key,unsigned value,unsigned type=4){
        put(b,p,key,2);put(b,p+2,type,2);put(b,p+4,1);put(b,p+8,value);p+=12;
    };
    tag(254,reduced);tag(256,w);tag(257,h);tag(258,8,3);tag(262,1,3);
    tag(273,data);tag(274,orientation,3);tag(278,h);tag(279,w*h);
    if(sub)tag(330,sub,13);
    put(b,p,next);
}
static void regions(){
    Bytes b(1024);
    put(b,0,0x002a4949);put(b,4,8);
    for(unsigned i=0;i<77;++i)b[600+i]=std::uint8_t(i*31);
    for(unsigned orientation=1;orientation<=8;++orientation){
        directory(b,8,150,11,7,600,orientation,0,300);
        directory(b,150,0,7,2,700);
        directory(b,300,0,5,3,800,orientation,1);
        b[700]=73;b[800]=119;
        auto pages=tiff_pages(TiffInput(b));
        require(pages.size()==2&&pages.front().levels.size()==1);
        require(tiff_level(pages.front(),5).offset==300&&tiff_level(pages.front(),6).offset==8);
        require(tiff_overview(TiffInput(b),pages.back()).pixels[0]==73);
        auto full=decode_tiff(b);
        auto roi=decode_tiff_region(TiffInput(b),8,{2,1,5,4});
        for(unsigned y=0;y<4;++y)
            require(!std::memcmp(roi.pixels.data()+20*y,full.pixels.data()+4*((y+1)*full.width+2),20));
        auto thumb=make_thumbnail(full,4,1);
        auto small=decode_tiff_region(TiffInput(b),8,{0,0,0,0,thumb.width,thumb.height,true});
        require(small.pixels==thumb.pixels);
    }
    directory(b,150,8,7,2,700);
    try{(void)tiff_pages(TiffInput(b));}catch(const std::runtime_error&){return;}
    require(false);
}
// A sparse BigTIFF stream with 64-bit tile addresses. Reading the unused
// second tile fails this test, even though the logical extent is valid.
struct Sparse final:ThumbnailInputStream{
    static constexpr U base=(1ull<<33)+128;
    Bytes header=Bytes(8192);
    U pos{},readBytes{};
    Sparse(){
        put(header,0,0x002b4949);put(header,4,8);put(header,8,16,8);put(header,16,8,8);
        unsigned p=24;
        auto tag=[&](unsigned key,U v,unsigned n=1){
            put(header,p,key,2);put(header,p+2,n>1?16:4,2);put(header,p+4,n,8);put(header,p+12,v,8);p+=20;
        };
        tag(256,32);tag(257,16);tag(258,8);tag(262,1);tag(322,16);tag(323,16);
        tag(324,240,2);tag(325,256,2);
        put(header,240,base,8);put(header,248,base+256,8);put(header,256,256,8);put(header,264,256,8);
    }
    bool length(U& n)override{n=base+512;return true;}
    void rewind()override{pos=0;}
    bool seek(U p)override{pos=p;return true;}
    ThumbnailReadResult read(std::span<std::uint8_t> b)override{
        if(pos<header.size()&&b.size()<=header.size()-pos)std::copy_n(header.data()+pos,b.size(),b.data());
        else if((pos==base&&b.size()==256)||(pos==base+32&&b.size()==128))std::fill(b.begin(),b.end(),37);
        else throw std::runtime_error("unexpected tile read");
        pos+=b.size();readBytes+=b.size();return {b.size(),false};
    }
};
static void sparse(){
    Sparse file;
    TiffInput input(Sparse::base+512,&file,[](void* ptr,U offset,std::span<std::uint8_t> out){
        auto& f=*static_cast<Sparse*>(ptr);f.seek(offset);f.read(out);
    });
    auto part=decode_tiff_region(input,0,{1,2,7,8});
    require(part.width==7&&part.height==8&&part.pixels[0]==37&&file.readBytes==8192+128);
    put(file.header,248,Sparse::base,8);
    auto thumb=decode_thumbnail_stream(file,8);
    require(thumb.bitmap.width==8&&thumb.bitmap.height==4&&thumb.bitmap.pixels.front()==37&&file.readBytes<32768);
}
static void floatingPoint(){
    // Zlib stored block, Predictor 3, samples [0, 0.5, 1] in binary32.
    // Delta bytes across the plane boundary exercise the carry between planes.
    Bytes b(512);
    put(b,0,0x002a4949);put(b,4,8);
    directory(b,8,0,3,1,300);
    put(b,8,12,2);put(b,10+3*12+8,32,2);
    auto tag=[&](unsigned index,unsigned key,unsigned value){
        const unsigned p=10+index*12;
        put(b,p,key,2);put(b,p+2,3,2);put(b,p+4,1);put(b,p+8,value,2);
    };
    tag(9,259,8);tag(10,317,3);tag(11,339,3);
    Bytes z{0x78,1,1,12,0,243,255,0,63,0,193,0,128,128,0,0,0,0,0};
    unsigned a=1,c=0;
    for(unsigned j=7;j<z.size();++j){a+=z[j];c+=a;}
    for(int k=3;k>=0;--k)z.push_back(std::uint8_t(((c<<16)|a)>>(8*k)));
    put(b,10+8*12+8,unsigned(z.size()));
    std::copy(z.begin(),z.end(),b.begin()+300);
    auto im=decode_tiff(b);
    require(im.pixels==Bytes{0,0,0,255,128,128,128,255,255,255,255,255});
    tag(9,259,1);tag(10,317,1);tag(11,339,2);
    put(b,300,0x80000000);put(b,304,0);put(b,308,0x7fffffff);put(b,10+8*12+8,12);
    require(decode_tiff(b).pixels==im.pixels);
}
static void rgbWords(){
    // Every unsigned word, both byte orders and a non-vector tail.
    for(bool little:{false,true}){
        constexpr unsigned width=65537;
        Bytes b(200+width*6);
        auto write=[&](unsigned at,unsigned v,unsigned size){
            for(unsigned i=0;i<size;++i)b.at(at+(little?i:size-1-i))=std::uint8_t(v>>(8*i));
        };
        write(0,little?0x4949:0x4d4d,2);write(2,42,2);write(4,8,4);write(8,7,2);
        unsigned p=10;
        auto tag=[&](unsigned id,unsigned value,unsigned type=4,unsigned n=1){
            write(p,id,2);write(p+2,type,2);write(p+4,n,4);write(p+8,value,type==3&&n==1?2:4);p+=12;
        };
        tag(256,width);tag(257,1);tag(258,150,3,3);tag(262,2,3);
        tag(273,200);tag(277,3,3);tag(279,width*6);
        for(unsigned i=0;i<3;++i)write(150+i*2,16,2);
        for(unsigned i=0;i<width*3;++i)write(200+i*2,i,2);
        auto im=decode_tiff(b);
        for(unsigned x=0;x<width;++x){
            for(unsigned k=0;k<3;++k)
                require(im.pixels[4*x+2-k]==(((3*x+k)&65535)*255+32767)/65535);
            require(im.pixels[4*x+3]==255);
        }
    }
}
static void mapPyramid(){
    Bytes b(1024);
    put(b,0,0x002a4949);put(b,4,8);
    directory(b,8,200,4,2,600);
    directory(b,200,0,2,1,700,1,1);
    auto tag=[&](unsigned p,unsigned key,unsigned n,unsigned value){
        put(b,p,key,2);put(b,p+2,3,2);put(b,p+4,n);put(b,p+8,value);
    };
    for(unsigned base:{8u,200u}){
        put(b,base,base==8?11:10,2);
        put(b,base+2+3*12+8,16,2);
        put(b,base+2+8*12+8,base==8?16:4);
        tag(base+2+9*12,339,1,2);
    }
    tag(10+10*12,34735,8,400);
    put(b,10+11*12,200);
    unsigned at=400;
    for(auto v:{1,1,0,1,3072,0,1,32618}){put(b,at,v,2);at+=2;}
    for(unsigned i=0;i<8;++i)put(b,600+i*2,(i%4)/2,2);
    put(b,702,1,2);
    auto pages=tiff_pages(TiffInput(b));
    require(pages.size()==1&&pages[0].epsg==32618&&pages[0].levels.size()==1);
    auto thumb=decode_thumbnail(b,2);
    require(thumb.info.path=="tiff-reduced-ifd");
    require(thumb.bitmap.pixels==Bytes{0,0,0,255,255,255,255,255});
    auto region=decode_tiff_region(TiffInput(b),8,{1,0,2,1});
    require(region.pixels==thumb.bitmap.pixels);
}
int main()try{
    regions();sparse();floatingPoint();rgbWords();mapPyramid();
    std::cout<<"TIFF pages, SubIFDs, orientation, area reduction and sparse BigTIFF PASS\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
