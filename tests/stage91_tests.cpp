#include "image_decode.hpp"
#include "j2k.hpp"
#include "jxr.hpp"
#include "png.hpp"
#include "scene.hpp"
#include "thumbnail_decode.hpp"
#include "tiff.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <cstring>
#include <iostream>
#include <source_location>
#include <stdexcept>

namespace {
using namespace cpv;
using Byte=std::uint8_t;
using Bytes=std::vector<Byte>;
void check(bool ok,std::source_location loc=std::source_location::current()){
    if(!ok)throw std::runtime_error("Stage 91 mismatch at line "+std::to_string(loc.line()));
}
template<class F> void reject(F fn){
    try{fn();}catch(const std::runtime_error&){return;}
    check(false);
}
void le(Bytes& b,size_t pos,size_t value,unsigned n=4){
    for(unsigned i=0;i<n;++i)b.at(pos+i)=Byte(value>>(8*i));
}
void big(Bytes& b,unsigned v,unsigned n=4){
    while(n)b.push_back(Byte(v>>(8*--n)));
}
void partial(const Bytes& b,const Image& expected,std::string_view kind){
    bool camera=false,damaged=false;
    auto im=decode_for_viewer(b,camera,nullptr,&damaged);
    check(damaged&&im.width==expected.width&&im.height==expected.height&&im.pixels==expected.pixels);
    auto th=decode_thumbnail(b,96);
    check(th.info.path==kind&&th.bitmap.width==im.width&&th.bitmap.height==im.height);
}
Bytes pack(unsigned compression,Bytes data,unsigned stride){
    Bytes b;
    if(compression==32773){
        for(size_t i=0;i<data.size();i+=stride){
            b.push_back(Byte(stride-1));
            b.insert(b.end(),data.begin()+i,data.begin()+i+stride);
        }
    }else if(compression==5){
        unsigned bits=0,n=0;
        auto add=[&](unsigned v){
            bits=(bits<<9)|v;n+=9;
            while(n>=8){n-=8;b.push_back(Byte(bits>>n));}
        };
        add(256);unsigned count=0;
        for(auto v:data){add(v);if(++count==128){add(256);count=0;}}
        add(257);
        if(n)b.push_back(Byte(bits<<(8-n)));
    }else if(compression==8){
        b={120,1,1,Byte(data.size()),Byte(data.size()>>8),Byte(~data.size()),Byte((~data.size())>>8)};
        unsigned a=1,c=0;
        for(auto v:data){b.push_back(v);a=(a+v)%65521;c=(a+c)%65521;}
        big(b,(c<<16)|a);
    }else b=data;
    return b;
}
Bytes tiff(bool wide,unsigned w,unsigned h,unsigned code,unsigned photo,unsigned rows,
           const std::vector<Bytes>& strips,bool tiles=false,unsigned predictor=1){
    unsigned planes=photo==2||photo==6?3:1,n=unsigned(strips.size());
    unsigned ptr=wide?8:4,field=wide?8:2,entry=wide?20:12,start=ptr*2;
    unsigned tags=11+tiles;
    Bytes b(start+field+tags*entry+ptr);
    b[0]=b[1]='I';b[2]=wide?43:42;if(wide)b[4]=8;le(b,ptr,start,ptr);
    le(b,start,tags,field);
    unsigned off=start+field;
    auto tag=[&](unsigned k,unsigned value,unsigned count=1){
        le(b,off,k,2);le(b,off+2,4,2);le(b,off+4,count,ptr);
        le(b,off+4+ptr,value,ptr);
        if(wide&&count==2){
            if(k==273){le(b,off+4+ptr,unsigned(b.size()+16));le(b,off+8+ptr,unsigned(b.size()+16+strips[0].size()));}
            else{le(b,off+4+ptr,strips[0].size());le(b,off+8+ptr,strips[1].size());}
        }
        off+=entry;
    };
    unsigned bits=unsigned(b.size());
    if(planes==3){b.resize(bits+12);for(unsigned i=0;i<3;++i)le(b,bits+4*i,8);}
    unsigned loc=n==1?unsigned(b.size()):unsigned(b.size()+8*n);
    tag(256,w);tag(257,h);tag(258,planes==3?bits:code==32766?2:8,planes);tag(259,code);tag(262,photo);
    if(!tiles)tag(273,n==1?loc:unsigned(b.size()),n);
    tag(277,planes);
    if(!tiles){
        tag(278,rows);tag(279,n==1?unsigned(strips.front().size()):unsigned(b.size()+4*n),n);
    }
    tag(284,planes>1?2:1);tag(317,predictor);
    if(tiles){
        tag(322,16);tag(323,rows);tag(324,unsigned(b.size()),n);tag(325,unsigned(b.size()+4*n),n);
    }
    if(n>1){
        auto dir=b.size();b.resize(loc);
        for(unsigned i=0;i<n;++i){
            le(b,dir+i*4,loc);le(b,dir+(n+i)*4,strips[i].size());loc+=unsigned(strips[i].size());
        }
    }
    for(auto& a:strips)b.insert(b.end(),a.begin(),a.end());
    return b;
}
void strips(){
    for(auto code:{1u,5u,8u,32773u})for(bool wide:{false,true})for(unsigned planes:{1u,3u}){
        std::vector<Bytes> strips;
        for(unsigned ch=0;ch<planes;++ch)for(unsigned i=0;i<2;++i)
            strips.push_back(pack(code,Bytes{Byte(10+20*i+ch),1,2,3,Byte(20+20*i+ch),4,5,6},4));
        auto b=tiff(wide,4,4,code,planes==3?2:1,2,strips,false,code==5||code==8?2:1);
        auto full=decode_tiff(b);
        check(full.width==4&&full.height==4&&full.pixels[2]==10);
        const auto offset=wide?16:8;
        size_t stop=b.size(),begin=stop-strips.back().size();
        unsigned best=0;
        for(size_t end=begin;end<stop;++end){
            Bytes part(b.begin(),b.begin()+end);
            reject([&]{decode_tiff(part);});
            auto recovered=recover_tiff_rows(std::span<const Byte>(part),offset);
            check(recovered.width==4&&recovered.height>=2&&recovered.height<=4);
            check(std::equal(recovered.pixels.begin(),recovered.pixels.end(),full.pixels.begin()));
            if(recovered.height==3)partial(part,recovered,"tiff-partial");
            best=std::max(best,recovered.height);
        }
        check(best>=3);
    }
    // NeXT literal, partial byte span and four two-pixel runs.
    auto raster=tiff(false,8,3,32766,1,3,{{0,27,27,64,0,1,0,1,27,2,66,130,194}});
    auto im=decode_tiff(raster);
    check(im.pixels[4]==85&&im.pixels[32]==255&&im.pixels[48]==0&&im.pixels[80]==170);
    raster.back()=195;reject([&]{decode_tiff(raster);});
}
void ycc(){
    for(unsigned code:{1u,5u,8u,32773u})for(bool tiles:{false,true}){
        unsigned w=16,h=32;
        std::vector<Bytes> strips;
        for(unsigned c=0;c<3;++c)for(unsigned i=0;i<2;++i){
            Bytes data(c?64:256,Byte(c?128:50+90*i));
            strips.push_back(pack(code,data,c?8:16));
        }
        auto b=tiff(false,w,h,code,6,16,strips,tiles);
        auto im=decode_tiff(b);
        for(size_t i=0;i<w*h;++i)for(unsigned c=0;c<3;++c)check(im.pixels[i*4+c]==(i<256?50:140));
        auto crop=decode_tiff_region(std::span<const Byte>(b),8,{5,14,6,4});
        check(crop.pixels[0]==50&&crop.pixels[48]==140);
    }
}
void region(){
    for(bool wide:{false,true}){
        struct Source {Bytes b;size_t total{};};
        Source s{tiff(wide,50000,16,1,1,16,{Bytes(50000*16)})};
        for(size_t i=0;i<800000;++i)s.b[s.b.size()-800000+i]=Byte(i);
        TiffInput reader(s.b.size(),&s,[](void* ptr,std::uint64_t pos,std::span<Byte> data){
            auto& source=*static_cast<Source*>(ptr);source.total+=data.size();
            check(pos+data.size()<=source.b.size());
            std::memcpy(data.data(),source.b.data()+pos,data.size());
        });
        auto im=decode_tiff_region(reader,wide?16:8,{49990,2,9,12});
        check(s.total<16384&&im.width==9&&im.height==12);
        for(unsigned y=0;y<12;++y)for(unsigned x=0;x<9;++x)
            check(im.pixels[(9*y+x)*4]==Byte((y+2)*50000+49990+x));
    }
}
void cgbi(){
    Bytes b{137,80,78,71,13,10,26,10};
    auto chunk=[&](unsigned k,Bytes values){
        big(b,unsigned(values.size()));auto p=b.size();big(b,k);
        b.insert(b.end(),values.begin(),values.end());
        big(b,image_crc32(std::span(b).subspan(p)));
    };
    chunk(0x43674249,{});
    chunk(0x49484452,{0,0,0,1,0,0,0,3,8,6,0,0,0});
    chunk(0x49444154,{1,15,0,240,255,0,30,40,50,100,2,1,2,3,4,0,1,2,3,4});
    auto stop=b.size()-5;
    chunk(0x49454e44,{});
    auto full=decode_png(b);
    b.resize(stop);
    reject([&]{decode_png(b);});
    auto result=decode_png_for_display(b);
    check(result.partial&&result.image.height==2&&result.image.pixels.size()==8);
    check(std::equal(result.image.pixels.begin(),result.image.pixels.end(),full.pixels.begin()));
}
void wavelet(){
    Bytes b{255,79,255,81,0,41,0,0};
    for(unsigned v:{16,16,0,0,8,8,0,0})big(b,v);
    b.insert(b.end(),{0,1,7,1,1,255,82,0,12,0,0,0,1,0,0,2,2,0,1,255,92,0,4,64,64});
    auto data=b.size();
    for(unsigned i=0;i<4;++i)b.insert(b.end(),{255,144,0,10,0,Byte(i),0,0,0,15,0,1,255,147,0});
    b.insert(b.end(),{255,217});
    auto image=decode_j2k(b);
    check(image.width==16&&image.height==16&&image.pixels[0]==128);
    for(size_t i=15;i<=60;++i){
        auto in=std::span<const Byte>(b).first(data+i);
        reject([&]{decode_j2k(in);});
        bool flag=false;
        if(i<30){reject([&]{decode_j2k(in,0,&flag);});continue;}
        auto prefix=decode_j2k(in,0,&flag);
        check(flag&&prefix.height==(i==60?16:8));
        check(std::equal(prefix.pixels.begin(),prefix.pixels.end(),image.pixels.begin()));
        if(i==40)partial(Bytes(in.begin(),in.end()),prefix,"j2k-partial");
    }
}
void xr(){
    // A single 8x8 gray tile, indexed frequency packets.
    Bytes b{
        73,73,188,1,32,0,0,0,36,195,221,111,3,78,254,75,177,133,61,119,
        118,141,201,62,0,0,0,0,0,0,0,0,8,0,1,188,1,0,16,0,
        0,0,8,0,0,0,2,188,4,0,1,0,0,0,0,0,0,0,128,188,
        4,0,1,0,0,0,8,0,0,0,129,188,4,0,1,0,0,0,8,0,
        0,0,130,188,11,0,1,0,0,0,0,0,128,63,131,188,11,0,1,0,
        0,0,0,0,128,63,192,188,4,0,1,0,0,0,134,0,0,0,193,188,
        4,0,1,0,0,0,56,0,0,0,0,0,0,0,87,77,80,72,79,84,
        79,0,17,68,192,4,0,7,0,7,0,128,32,8,0,0,1,0,0,0,
        8,0,20,255,255,0,0,1,1,133,123,224,0,0,0,1,2,0,0,0,
        0,0,0,0,0,0,0,1,3,72,
    };
    Image full;read_jxr(b,&full);
    check(full.width==8&&full.height==8);
    for(auto bytes:{173u,185u}){
        auto in=std::span<const Byte>(b).first(bytes);
        reject([&]{Image invalid;read_jxr(in,&invalid);});
        Image coarse;bool damaged=false;read_jxr(in,&coarse,&damaged);
        check(damaged&&coarse.width==(bytes==173?1:2)&&coarse.height==coarse.width);
        check(coarse.pixels[0]==255&&coarse.pixels[3]==255);
        partial(Bytes(in.begin(),in.end()),coarse,"jxr-partial");
    }
}
void nested(){
    Bytes b{'R','I','V','E',7,0,0,0};
    auto real=[&](unsigned k,float x){
        b.push_back(Byte(k));auto n=b.size();b.resize(n+4);le(b,n,std::bit_cast<unsigned>(x));
    };
    auto board=[&](){b.push_back(1);real(7,64);real(8,32);b.push_back(0);};
    board();b.insert(b.end(),{92,5,0,197,1,1,0});
    auto loop=b;loop[loop.size()-2]=0;
    reject([&]{parse_scene(loop);});
    board();b.insert(b.end(),{3,5,0});real(13,12);real(14,16);
    b.insert(b.end(),{0,7,5,1});real(20,10);real(21,10);
    b.insert(b.end(),{0,20,5,1,0,18,5,3,37,0,0,255,255,0,31,56,30,57,6,59,1,0,
                      25,51,1,0,26,53,13,0,30,67,0,68,1});
    real(70,12);b.insert(b.end(),{0,30,67,6});real(70,52);b.push_back(0);
    auto movie=parse_scene(b);
    check(movie.frames==6&&movie.draw(0,0).pixels!=movie.draw(3,0).pixels);
    check(decode_thumbnail(b,32).bitmap.width==32);
}
}
int main()try{
    strips();ycc();region();cgbi();wavelet();xr();nested();
    std::cout<<"Native strip, scanline, wavelet, band and nested scene tests passed\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
