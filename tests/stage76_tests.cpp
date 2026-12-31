#include "apng.hpp"
#include "benchmark_encode.hpp"
#include "decode_policy.hpp"
#include "deflate.hpp"
#include "png.hpp"
#include "heif_alpha.hpp"
#include "jxl.hpp"
#include "thumbnail_decode.hpp"
#include "webp_animation.hpp"
#include <algorithm>
#include <iostream>
#include <stdexcept>

namespace {
using namespace cpv;
void check(bool ok,const char* reason){if(!ok)throw std::runtime_error(reason);}

void predictors(){
    using Bytes=std::vector<std::uint8_t>;
    constexpr unsigned w=257,h=320,stride=4*w+1;
    Bytes png{137,80,78,71,13,10,26,10};
    auto be=[&](unsigned v){for(int i=24;i>=0;i-=8)png.push_back(std::uint8_t(v>>i));};
    auto chunk=[&](unsigned id,const Bytes& b){
        be(unsigned(b.size()));auto start=png.size();be(id);
        png.insert(png.end(),b.begin(),b.end());
        be(image_crc32(std::span(png).subspan(start)));
    };
    chunk(0x49484452,{0,0,1,1,0,0,1,64,8,6,0,0,0});
    chunk(0x49444154,{});chunk(0x49454e44,{});
    Bytes scratch;
    for(unsigned pass=1;pass<=2;++pass){
        Bytes raw(h*stride);
        for(unsigned y=0;y<h;++y){
            auto* p=raw.data()+y*stride;
            p[0]=std::uint8_t(y%8==0?0:y%8==3?1:y%8==6?4:2);
            if(p[0]!=2)for(unsigned x=1;x<stride;++x)p[x]=std::uint8_t(x*pass+3*y);
            else if(y%8==7)p[stride-1]=1;
        }
        auto data=deflate::encode_zlib(raw);
        Bytes got;
        bool same=false;
        PngRow emit=[&](auto row){
            unsigned y=unsigned(got.size()/(stride-1));
            check(same==(raw[y*stride]==2&&y%8!=7),"Up equality");
            got.insert(got.end(),row.begin(),row.end());
        };
        decode_png_frame(png,data,&emit,&same,&scratch);
        ScopedDecodePolicy plain({true,true});
        check(got==decode_png_frame(png,data).pixels,"vertical history");
        data.back()^=1;
        bool rejected=false;
        try{decode_png_frame(png,data,nullptr,nullptr,&scratch);}
        catch(const std::runtime_error&){rejected=true;}
        check(rejected,"checksum");
    }
}

void strips(unsigned k){
    auto data=bench::encode::make(k);
    auto read=[&](const OpaqueBands* sink){
        if(k==7){
            auto h=parse_heif_for_display(data);
            return decode_heif_image(data,h,h.graph.items.primary_id,4,sink);
        }
        JxlInfo info{};
        std::vector<int> gray;
        bool preview=false;
        return jxl_thumbnail(data,256,16384,64000000,32,info,preview,gray,64000000,sink);
    };
    const auto ref=read(nullptr);
    check(ref.width==4000&&ref.height==3000&&ref.pixels.size()==48000000,"reference dimensions");
    unsigned y=0,n=0;
    OpaqueBands verify=[&](const Image& band,unsigned height){
        check(height==ref.height&&band.width==ref.width&&band.height&&band.height<=height-y,"range");
        check(band.pixels.size()==band.width*band.height*4ull&&band.pixels.size()<=(8u<<20),"storage");
        check(std::equal(band.pixels.begin(),band.pixels.end(),ref.pixels.data()+4ull*band.width*y),"band");
        ++n;y+=band.height;
    };
    check(read(&verify).pixels.empty()&&y==ref.height&&n>=6,"band selection");
    struct Stop{};
    unsigned calls=0;
    OpaqueBands cancel=[&](const Image&,unsigned){if(++calls==2)throw Stop{};};
    try{read(&cancel);check(false,"cancel");}catch(const Stop&){}
    check(calls==2,"abort before next strip");
    for(unsigned edge:{96,191,256,513,1024}){
        const auto thumb=decode_thumbnail(data,edge);
        const auto oracle=make_thumbnail(ref,edge);
        const auto& b=thumb.bitmap;
        check(b.width==oracle.width&&b.height==oracle.height&&b.has_alpha==oracle.has_alpha&&
              b.pixels==oracle.pixels,"thumbnail");
        check(thumb.info.decoded_width==ref.width&&thumb.info.decoded_height==ref.height,"source dimensions");
    }
    std::cout<<k<<" checked "<<n<<" bands\n";
}
template<class Reader> void animation(unsigned index,Reader read){
    const auto data=bench::encode::make(index);
    const auto a=read(data);
    ScopedDecodePolicy scalar({true,true});
    const auto b=read(data);
    check(a.frames.size()==12&&a.frames.size()==b.frames.size(),"animation length");
    for(unsigned i=0;i<a.frames.size();++i){
        const auto& p=a.frames[i].image;
        const auto& q=b.frames[i].image;
        check(p.width==q.width&&p.height==q.height&&!p.pixels.empty()&&p.pixels==q.pixels,"animation pixels");
    }
}
}
int main()try{
    predictors();strips(7);strips(11);
    animation(14,[](const auto& b){return cpv::prepare_webp_playback(b);});
    animation(15,[](const auto& b){return cpv::decode_apng(b);});
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
