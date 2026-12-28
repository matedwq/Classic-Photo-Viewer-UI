#include "animation_rows.hpp"
#include "benchmark_encode.hpp"
#include "diagnostic.hpp"
#include "deflate.hpp"
#include "gif.hpp"
#include "image_decode.hpp"
#include "jpeg.hpp"
#include "photo_detail.hpp"
#include "png.hpp"
#include "thumbnail_decode.hpp"
#include "tiff.hpp"
#include "webp_container.hpp"
#include "webp_alpha.hpp"
#include "viewer_playback.hpp"
#include <array>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
namespace {
using namespace cpv;
using Bytes=std::vector<std::uint8_t>;
void require(bool ok,const char* what){if(!ok)throw std::runtime_error(what);}
template<class F> void reject(F f){
    try{f();}catch(const std::runtime_error&){return;}
    throw std::runtime_error("unexpected decoder success");
}
void le(Bytes& b,unsigned x,unsigned n){
    while(n--){b.push_back(std::uint8_t(x));x>>=8;}
}
void be(Bytes& b,unsigned x){
    for(int i=24;i>=0;i-=8)b.push_back(std::uint8_t(x>>i));
}
void chunk(Bytes& b,const char* tag,const Bytes& data){
    be(b,unsigned(data.size()));
    const auto start=b.size();
    b.insert(b.end(),tag,tag+4);
    b.insert(b.end(),data.begin(),data.end());
    be(b,image_crc32(std::span(b).subspan(start)));
}
// Generate a 104,861,696-pixel RGBA PNG without allocating its raster.
// One literal pixel and 400 distance-four copies per non-interlaced row.
Bytes panorama(){
    constexpr unsigned w=25601,h=4096;
    Bytes data{0x78,1};
    unsigned acc=0,count=0;
    auto bits=[&](unsigned v,unsigned n){
        acc|=v<<count;count+=n;
        while(count>=8){data.push_back(std::uint8_t(acc));acc>>=8;count-=8;}
    };
    auto code=[&](unsigned x,unsigned n){
        while(n){--n;bits((x>>n)&1,1);}
    };
    auto literal=[&](unsigned v){if(v<144)code(v+48,8);else code(v+256,9);};
    bits(3,3);
    std::uint64_t a=1,b=0;
    for(unsigned y=0;y<h;++y){
        literal(0);
        const unsigned r=(y/8)&255,g=23,blue=192,alpha=y%128<8?0:231;
        for(auto v:{r,g,blue,alpha})literal(v);
        for(unsigned j=0;j<400;++j){code(196,8);bits(29,5);code(3,5);}
        const auto sum=r+g+blue+alpha;
        b=(b+a*(1+4*w)+std::uint64_t(w)*(4*r+3*g+2*blue+alpha)+2ull*w*(w-1)*sum)%65521;
        a=(a+w*sum)%65521;
    }
    code(0,7);
    if(count)bits(0,8-count);
    be(data,unsigned((b<<16)|a));
    Bytes out{137,80,78,71,13,10,26,10},ihdr;
    be(ihdr,w);be(ihdr,h);ihdr.insert(ihdr.end(),{8,6,0,0,0});
    chunk(out,"IHDR",ihdr);chunk(out,"IDAT",data);chunk(out,"IEND",{});
    return out;
}
void regions(){
    auto file=panorama();
    std::shared_ptr<const PhotoDetail> detail;
    auto owned=file;
    auto view=open_png_view(owned,detail);
    require(detail&&detail->width==25601&&detail->height==4096&&!view.partial&&
            view.image.width==4096&&view.image.height==655,"overview dimensions");
    const auto thumb=decode_thumbnail(file,256);
    require(thumb.bitmap.width==256&&thumb.bitmap.height==41,"large thumbnail");
    for(auto x:{0u,12471u,25400u})for(auto y:{0u,62u,2024u,3999u}){
        auto im=detail->region(x,y,201,97);
        for(unsigned i=0;i<97;++i)for(unsigned j=0;j<201;++j){
            const auto* q=im.pixels.data()+4*(i*201+j);
            require(q[0]==192&&q[1]==23&&q[2]==(((y+i)/8)&255)&&
                    q[3]==((y+i)%128<8?0:231),"native PNG detail");
        }
    }
    std::stop_source cancelled;cancelled.request_stop();
    reject([&]{detail->region(0,0,1,1,cancelled.get_token());});
    reject([&]{detail->region(25600,0,2,1);});
    reject([&]{decode_png(file);}); // full-frame limit unchanged
    file.back()^=1;
    reject([&]{open_png_view(file,detail);});
    require(!detail,"no stale source");
}
void jpeg(){
    const bench::encode::Source scene{144,96,bench::Scene::city,{}};
    for(bool progressive:{false,true}){
        auto b=bench::encode::jpeg(scene,progressive);
        const auto ref=decode_jpeg(b).pixels;
        const auto thumbnail=decode_thumbnail(b,48).bitmap.pixels;
        auto marker=[&](unsigned m){
            for(std::size_t i=0;i+1<b.size();++i)if(b[i]==255&&b[i+1]==m)return i;
            throw std::runtime_error("missing test marker");
        };
        const auto sof=marker(progressive?0xc2:0xc0),sos=marker(0xda);
        b[sof+5]=b[sof+6]=0;
        auto pos=sos+2+256*b.at(sos+2)+b.at(sos+3);
        while(b.at(pos)!=255||!b.at(pos+1)||(b.at(pos+1)>=0xd0&&b.at(pos+1)<=0xd7))++pos;
        reject([&]{decode_jpeg(b);});
        b.insert(b.begin()+pos,{255,0xdc,0,4,0,96});
        require(decode_jpeg(b).pixels==ref,"JPEG define number of lines");
        require(decode_thumbnail(b,48).bitmap.pixels==thumbnail,"JPEG DNL thumbnail");
        b[pos+3]=3;
        reject([&]{decode_jpeg(b);});
    }
}
Bytes lab(unsigned photo,unsigned depth,bool little,bool alpha=false){
    const auto stop=photo==8?0u:128u,mid=photo==10?96u:stop;
    Bytes b(2,std::uint8_t(little?'I':'M'));
    auto put=[&](unsigned x,unsigned n){
        for(unsigned i=0;i<n;++i)b.push_back(std::uint8_t(x>>(8*(little?i:n-1-i))));
    };
    const unsigned samples=alpha?4:3,offset=alpha?134:122;
    put(42,2);put(8,4);put(alpha?10:9,2);
    auto tag=[&](unsigned t,unsigned v){put(t,2);put(3,2);put(1,4);put(v,2);put(0,2);};
    tag(256,2);tag(257,1);
    put(258,2);put(3,2);put(samples,4);put(offset,4);
    tag(259,1);tag(262,photo);tag(273,offset+2*samples);tag(277,samples);tag(278,1);tag(279,2*samples*depth/8);
    if(alpha)tag(338,2);
    put(0,4);
    for(unsigned i=0;i<samples;++i)put(depth,2);
    if(depth==4)b.insert(b.end(),{0x12,0x37,0x45,0x60});
    else for(unsigned l:{0u,255u}){
        for(auto v:{l,stop,mid})put(v<<(depth-8),depth/8);
        if(alpha)put(l?0:119*(depth==16?257:1),depth/8);
    }
    return b;
}
void colour(){
    for(bool le:{false,true})for(unsigned type:{8u,9u,10u})for(unsigned bits:{8u,16u}){
        if(type==10&&bits!=8)continue;
        auto b=lab(type,bits,le);
        auto im=decode_tiff(b);
        require(im.pixels[0]==0&&im.pixels[1]==0&&im.pixels[2]==0&&im.pixels[3]==255&&
                im.pixels[4]>=253&&im.pixels[5]>=253&&im.pixels[6]>=253&&im.pixels[7]==255,"Lab black and white");
        require(decode_thumbnail(b,64).bitmap.width==2,"Lab thumbnail");
        auto straight=lab(type,bits,le,true);
        im.pixels[3]=119;im.pixels[7]=0;
        require(decode_tiff(straight).pixels==im.pixels,"Lab unassociated transparency");
        require(decode_thumbnail(straight,64).bitmap.has_alpha,"Lab thumbnail alpha");
    }
    for(bool le:{true,false}){
        auto im=decode_tiff(lab(2,4,le,true));
        require(im.pixels==Bytes{51,34,17,119,102,85,68,0},"packed RGBA4444");
    }
}
void bitmap(){
    for(auto bits:{8u,16u,32u}){
        const unsigned palette=bits==8?8:0,offset=54+palette,stride=(3*bits+31)/32*4;
        Bytes b{'B','M'};
        le(b,offset+2*stride,4);le(b,0,4);le(b,offset,4);le(b,40,4);le(b,3,4);le(b,2,4);
        le(b,1,2);le(b,bits,2);le(b,0,4);le(b,2*stride,4);le(b,0,4);le(b,0,4);le(b,bits==8?2:0,4);le(b,0,4);
        if(palette)b.insert(b.end(),{0,0,0,0,8,16,31,0});
        b.resize(offset+stride*2,1);
        const auto reference=decode_bmp(b);
        b.resize(offset+stride+bits/8+unsigned(bits>8));
        reject([&]{decode_bmp(b);});
        bool partial=false;
        auto im=decode_bmp_for_display(b,partial);
        require(partial&&im.pixels[3]==255&&im.pixels[7]==0&&im.pixels[11]==0&&
                std::equal(im.pixels.begin()+12,im.pixels.end(),reference.pixels.begin()+12),"BMP prefix");
        require(decode_thumbnail(b,96).info.path=="bmp-partial","BMP partial thumbnail");
    }
    Bytes dib;for(auto v:{16,2,1})le(dib,v,4);
    le(dib,1,2);le(dib,24,2);dib.insert(dib.end(),{1,2,3,4,5,6,0,0});
    require(decode_image(dib).pixels==Bytes{1,2,3,255,4,5,6,255},"OS/2 short DIB");
    require(decode_thumbnail(dib,32).bitmap.width==2,"DIB thumbnail");
}
void webp_metadata(){
    const bench::encode::Source scene{144,96,bench::Scene::city,{}};
    auto b=bench::encode::webp(scene,true,1);
    const auto reference=decode_image(b).pixels;
    const auto thumbnail=decode_thumbnail(b,64).bitmap.pixels;
    b.insert(b.begin()+12,{'V','P','8','X',10,0,0,0,4,0,0,0,143,0,0,95,0,0});
    b.insert(b.end(),{'X','M','P',' ',5,0,0,0,1,2,3,4,5,1});
    for(unsigned i=0;i<4;++i)b[4+i]=std::uint8_t((b.size()-8)>>(8*i));
    for(unsigned i=0;i<2;++i){
        reject([&]{parse_webp(b);});
        bool preview=false,partial=false;
        require(decode_for_viewer(b,preview,nullptr,&partial).pixels==reference&&!partial,"WebP metadata");
        require(decode_thumbnail(b,64).bitmap.pixels==thumbnail,"WebP metadata thumbnail");
        b.resize(b.size()-4);
    }
}
void scanlines(){
    for(unsigned stride:{511,512,7681,32768,32769}){
        const unsigned count=21+196608/stride;
        Bytes raw(std::size_t(count)*stride);
        for(unsigned y=0;y<count;++y)for(unsigned x=0;x<stride;++x)
            raw[y*stride+x]=std::uint8_t(y<8?255:(x*31)^(y/7));
        raw[9*stride-1]^=1;
        auto z=deflate::encode_zlib(raw,1,deflate::BlockMode::stored);
        auto read=[&]{
            unsigned i=0;
            deflate::inflate_zlib_rows(z,stride,count,[&](auto row){
                require(i<count&&row.size()==stride&&std::equal(row.begin(),row.end(),
                        raw.begin()+stride*i),"repeated line at history boundary");
                ++i;
            });
            require(i==count,"scanline count");
        };
        read();
        z.back()^=1;
        reject(read);
    }
    // Switch from repeated Sub rows to a vertical predictor. A borrowed
    // BGRA output row must yield exactly the preceding straight RGBA.
    Bytes png{137,80,78,71,13,10,26,10},header;
    be(header,512);be(header,192);
    header.insert(header.end(),{8,6,0,0,0});
    chunk(png,"IHDR",header);
    Bytes raw;
    for(unsigned i=0;i<192;i++){
        raw.push_back(i%4==3?2:1);
        for(unsigned j=0;j<2048;++j)raw.push_back(i%4==3?0:std::uint8_t(j*7+1));
    }
    chunk(png,"IDAT",deflate::encode_zlib(raw));chunk(png,"IEND",{});
    Bytes out;
    png_rows(png,[&](auto line){out.insert(out.end(),line.begin(),line.end());});
    require(out==decode_png(png).pixels,"Sub to Up");
    for(unsigned i=0;i<192;++i)
        require(out[2048*i]==15&&out[2048*i+1]==8&&out[2048*i+2]==1&&out[2048*i+3]==22,"vertical filter colour");
}
void animation(){
    for(unsigned id:{14,15}){
        auto b=bench::encode::make(id);
        auto make=[&]{
            bool partial=false;
            if(id==15)return ViewerPlayback(prepare_apng_viewer(b,partial));
            return ViewerPlayback(prepare_webp_viewer(Bytes(b)));
        };
        auto p=make(),reference=make();
        unsigned packed=0;
        for(unsigned i=0;i<25;++i){
            if(i)require(p.advance()&&reference.advance(),"loop");
            const auto& original=reference.image();
            if(auto* rows=p.direct_rows()){
                Bytes dst(original.pixels.size());
                for(unsigned k=0;k<3;++k)
                    rows->render(k*rows->height()/3,(k+1)*rows->height()/3,dst.data(),
                        [](const auto* src,auto* d,unsigned width){std::copy_n(src,4*width,d);});
                require(dst==original.pixels,"direct row bands");
                ++packed;
            }
            if(i%3==0)require(p.image().pixels==original.pixels,"lazy straight pixels");
        }
        require(packed,"no compact rows");
    }
}
}
int main()try{
    jpeg();colour();bitmap();webp_metadata();animation();scanlines();regions();
    std::cout<<"DNL, Lab, DIB, recovery, animation bands and 12 panorama regions passed\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
