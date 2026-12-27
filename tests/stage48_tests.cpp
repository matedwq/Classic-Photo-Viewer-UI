#include "apng_playback.hpp"
#include "deflate.hpp"
#include "image_decode.hpp"
#include "photo_detail.hpp"
#include "png.hpp"
#include "thumbnail_decode.hpp"
#include "tiff.hpp"
#include <algorithm>
#include <iostream>
#include <stdexcept>

namespace {
using namespace cpv;
using Bytes=std::vector<std::uint8_t>;
void check(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
template<class F> void reject(F f){
    try{f();}catch(const std::runtime_error&){return;}
    throw std::runtime_error("accepted invalid image");
}
void put(Bytes& b,std::uint64_t v,unsigned n=4,bool le=false){
    for(unsigned i=0;i<n;++i)b.push_back(std::uint8_t(v>>(8*(le?i:n-1-i))));
}
Bytes strips(bool big,bool le,unsigned orientation=1){
    Bytes b;
    const unsigned field=big?8:4;
    auto word=[&](unsigned v,unsigned n=2){put(b,v,n,le);};
    const unsigned start=(big?16:8)+(big?8:2)+10*(big?20:12)+field;
    const unsigned pixels=start+4*field;
    word(le?0x4949:0x4d4d);word(big?43:42);
    if(big){word(8);word(0);}
    word(big?16:8,field);word(10,big?8:2);
    auto tag=[&](unsigned t,unsigned v,bool array=false){
        word(t);word(array?(big?16:4):3);word(array?2:1,field);
        if(array)word(v,field);
        else{word(v);word(0,field-2);}
    };
    tag(256,5);tag(257,6);tag(258,8);tag(259,1);tag(262,1);
    tag(273,start,true);tag(274,orientation);tag(277,1);tag(278,3);tag(279,start+field*2,true);
    word(0,field);word(pixels,field);word(pixels+15,field);word(15,field);word(15,field);
    for(unsigned i=0;i<30;++i)b.push_back(std::uint8_t(i*7));
    return b;
}
void tiffs(){
    for(bool big:{false,true})for(bool little:{false,true}){
        auto b=strips(big,little);
        auto expected=decode_tiff(b);
        for(unsigned cut=1;cut<=30;++cut){
            auto src=std::span(b).first(b.size()-cut);
            reject([&]{decode_tiff(src);});
            bool camera=false,partial=false;
            const unsigned rows=(30-cut)/5;
            if(!rows){reject([&]{decode_for_viewer(src,camera);});continue;}
            auto shown=decode_for_viewer(src,camera,nullptr,&partial);
            check(partial&&!camera&&shown.width==5&&shown.height==rows&&
                std::equal(shown.pixels.begin(),shown.pixels.end(),expected.pixels.begin()),"TIFF prefix");
            auto thumb=decode_thumbnail(src,96);
            check(thumb.info.path=="tiff-partial"&&thumb.bitmap.pixels==shown.pixels,"TIFF thumb");
        }
        auto turned=strips(big,little,6);turned.pop_back();
        reject([&]{recover_tiff_rows(std::span<const std::uint8_t>(turned),0);});
    }
}
void chunk(Bytes& b,const char* name,const Bytes& data){
    put(b,data.size());const auto start=b.size();
    b.insert(b.end(),name,name+4);b.insert(b.end(),data.begin(),data.end());
    put(b,image_crc32(std::span(b).subspan(start)));
}
void pngs(){
    Bytes b{137,80,78,71,13,10,26,10};
    chunk(b,"IHDR",{0,0,0,3,0,0,0,3,8,3,0,0,0});
    chunk(b,"PLTE",{255,0,0,0,255,0});
    // The first index of row two is valid. Its second exceeds the palette.
    chunk(b,"IDAT",deflate::encode_zlib(Bytes{0,1,0,0,1,1,1,0,0,0,0,0}));chunk(b,"IEND",{});
    reject([&]{decode_png(b);});
    auto shown=decode_png_for_display(b);
    check(shown.partial&&shown.image.height==1&&shown.image.pixels==Bytes{0,255,0,255,0,0,255,255,0,0,255,255},"PNG row");
    check(decode_thumbnail(b,96).bitmap.pixels==shown.image.pixels,"PNG thumbnail");
    b.resize(8);
    chunk(b,"IHDR",{0,0,0,2,0,0,0,1,8,6,0,0,0});
    chunk(b,"acTL",{0,0,0,4,0,0,0,1});
    unsigned seq=0;
    for(unsigned f=0;f<4;++f){
        Bytes hdr;put(hdr,seq++);put(hdr,f?1:2);put(hdr,1);put(hdr,f==2);put(hdr,0);
        put(hdr,f+1,2);put(hdr,60,2);put(hdr,f==1?2:f==2?1:0,1);put(hdr,f==3,1);
        chunk(b,"fcTL",hdr);
        auto z=deflate::encode_zlib(f==0?Bytes{0,255,0,0,255,0,0,255,255}:
                f==3?Bytes{0,0,255,0,0}:Bytes{0,0,255,0,255});
        const auto split=f==1?z.size()/2:z.size();
        for(std::size_t p=0;p<z.size();p+=split){
            Bytes data;if(f)put(data,seq++);
            data.insert(data.end(),z.begin()+p,z.begin()+std::min(z.size(),p+split));
            chunk(b,f?"fdAT":"IDAT",data);
        }
    }
    chunk(b,"IEND",{});
    ApngPlayback play(decode_apng(b));
    check(play.presentation_ns()==16666667&&play.advance()&&play.image().pixels[1]==255,"first frame time");
    check(play.advance()&&play.image().pixels==Bytes{0,0,255,255,0,255,0,255},"dispose previous");
    check(play.advance()&&play.image().pixels==Bytes{0,0,255,255,0,0,0,0},"dispose background");
    check(!play.advance()&&play.finished(),"animation loop count");
    for(unsigned n:{2u,4u,8u}){
        Bytes rows(517*90);
        for(std::size_t i=0;i<rows.size();++i)rows[i]=std::uint8_t(i%n);
        auto z=deflate::encode_zlib(rows);std::size_t pos=0;
        deflate::inflate_zlib_rows(z,517,90,[&](auto row){
            check(std::equal(row.begin(),row.end(),rows.begin()+pos),"split match");pos+=row.size();
        });check(pos==rows.size(),"row count");
    }
}
Bytes jpeg(unsigned w,unsigned h,bool progressive){
    Bytes b{255,216,255,219,0,67,0};
    b.insert(b.end(),64,16);
    b.insert(b.end(),{255,196,0,39,0,1});b.insert(b.end(),16,0);
    b.insert(b.end(),{16,1,1});b.insert(b.end(),14,0);b.insert(b.end(),{0,1});
    b.insert(b.end(),{255,std::uint8_t(progressive?194:192),0,11,8});
    put(b,h,2);put(b,w,2);b.insert(b.end(),{1,1,17,0});
    const auto blocks=((w+7)/8)*((h+7)/8);
    b.insert(b.end(),{255,218,0,8,1,1,0,0,std::uint8_t(progressive?0:63),0});
    if(progressive){
        check(blocks%40==0,"fixture alignment");
        b.insert(b.end(),blocks/8,0);
        b.insert(b.end(),{255,218,0,8,1,1,0,1,63,0});
        // One unit of horizontal AC in every fifth block, followed by EOB.
        b.insert(b.end(),blocks/5,0xa0);
    }else b.insert(b.end(),blocks/4,0);
    b.insert(b.end(),{255,217});return b;
}
void zoom(){
    const auto small=decode_jpeg(jpeg(40,64,true));
    for(bool progressive:{false,true}){
        auto b=jpeg(20000,10000,progressive);
        auto thumb=decode_thumbnail(b,256);
        check(thumb.bitmap.width==256&&thumb.bitmap.height==128,"200 MP thumbnail");
        std::shared_ptr<const PhotoDetail> source;
        auto overview=open_jpeg_view(b,source,progressive?1:8);
        check(source&&overview.reduction>1&&!overview.partial&&source->width==20000,"200 MP overview");
        for(unsigned x:{0u,7993u,19951u}){
            auto tile=source->region(x,9983,49,17);
            for(unsigned i=0;i<49*17;++i){
                auto value=progressive?small.pixels[4*((x+i%49)%40)]:128;
                check(tile.pixels[i*4]==value&&tile.pixels[i*4+3]==255,"200 MP zoom");
            }
        }
        std::stop_source cancelled;cancelled.request_stop();
        reject([&]{source->region(0,0,8,8,cancelled.get_token());});
        reject([&]{source->region(19999,0,2,1);});
    }
}
}
int main()try{
    tiffs();pngs();zoom();
    std::cout<<"Stage 48 TIFF / BigTIFF, PNG, APNG, streaming matches and 200 MP JPEG zoom passed\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
