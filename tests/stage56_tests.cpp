#include "benchmark_encode.hpp"
#include "decode_policy.hpp"
#include "png.hpp"
#include "viewer_playback.hpp"
#include <algorithm>
#include <iostream>
#include <stdexcept>
#include <string_view>

namespace {
using namespace cpv;
using Bytes=std::vector<std::uint8_t>;
void check(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
static_assert(lookahead_frames(800,600,50000000)==3);
static_assert(lookahead_frames(1920,1080,100000000)==2);
static_assert(lookahead_frames(3840,2160,16666667)==1);
static_assert(lookahead_frames(4096,2160,16666667)==0);
static_assert(lookahead_frames(1,1,500000001)==0);
static_assert(lookahead_frames(~0u,~0u,1)==0);

void set(Bytes& b,std::size_t pos,unsigned n,bool little=false){
    for(unsigned i=0;i<4;++i)b.at(pos+i)=std::uint8_t(n>>(8*(little?i:3-i)));
}
void compare(ViewerPlayback viewer,ViewerPlayback reference,unsigned count){
    for(unsigned n=0;n<=count;++n){
        check(viewer.image().pixels==reference.image().pixels,"long animation pixels");
        check(viewer.index()==n%count&&reference.index()==n%12&&viewer.completed_plays()==n/count&&
              viewer.presentation_ns()==reference.presentation_ns(),"long animation clock");
        if(n!=count)check(viewer.advance()&&reference.advance(),"premature stop");
    }
}
void gif(){
    auto bytes=bench::encode::make(13);
    constexpr unsigned start=13+768+19;
    check(bytes.at(start)==33&&bytes.back()==59,"GIF input");
    // Include interlace, transparency, and PREVIOUS in the deferred tail.
    std::size_t second=start+19;
    while(bytes.at(second))second+=1+bytes.at(second);
    ++second;
    check(bytes.at(second)==33,"second GIF control");
    bytes[second+3]=13;
    bytes[second+17]|=64;
    auto plain=decode_gif(bytes);
    const Bytes loop(bytes.begin()+start,bytes.end()-1);
    bytes.pop_back();
    for(unsigned i=1;i<24;++i)bytes.insert(bytes.end(),loop.begin(),loop.end());
    bytes.push_back(59);
    bool partial=false;
    auto movie=prepare_gif_viewer(bytes,partial);
    bytes={};
    check(!partial&&movie.frames().size()==288&&movie.frames().back().stream,"GIF stream");
    compare(ViewerPlayback(std::move(movie)),ViewerPlayback(std::move(plain)),288);
}
void webp(){
    auto bytes=bench::encode::make(14);
    auto plain=decode_webp_animation(bytes);
    constexpr unsigned start=12+18+14;
    check(bytes.at(start)=='A'&&bytes[start+1]=='N',"WebP input");
    const Bytes loop(bytes.begin()+start,bytes.end());
    bytes.insert(bytes.end(),loop.begin(),loop.end());
    set(bytes,4,unsigned(bytes.size()-8),true);
    auto movie=prepare_webp_viewer(std::move(bytes));
    check(movie.source&&movie.ranges.size()==24,"WebP stream");
    compare(ViewerPlayback(std::move(movie)),ViewerPlayback(std::move(plain)),24);
}
Bytes png_loops(const Bytes& src,unsigned repeats,bool blend,bool broken){
    Bytes result(src.begin(),src.begin()+8);
    unsigned seq=0,frame=0;
    auto chunk=[&](std::string_view tag,Bytes payload){
        auto pos=result.size();
        result.resize(pos+4);
        set(result,pos,unsigned(payload.size()));
        result.insert(result.end(),tag.begin(),tag.end());
        result.insert(result.end(),payload.begin(),payload.end());
        auto crc=image_crc32(std::span(result).subspan(pos+4));
        auto at=result.size();
        result.resize(at+4);
        set(result,at,crc);
    };
    for(unsigned i=0;i<repeats;++i){
        for(std::size_t p=8;p<src.size();){
            unsigned size=0;
            for(unsigned k=0;k<4;++k)size=size*256+src.at(p+k);
            std::string_view tag(reinterpret_cast<const char*>(src.data()+p+4),4);
            Bytes b(src.begin()+p+8,src.begin()+p+8+size);
            p+=size+12;
            if(tag=="IEND"||(i&&(tag=="IHDR"||tag=="acTL")))continue;
            if(tag=="acTL")set(b,0,repeats*12);
            if(tag=="IDAT"&&i){tag="fdAT";b.insert(b.begin(),4,0);}
            if(tag=="fcTL"&&frame++%12>1&&blend){
                b.at(24)=2;
                b.at(25)=1;
            }
            if(tag=="fcTL"||tag=="fdAT")set(b,0,seq++);
            if(broken&&tag=="fdAT"&&seq==11)b.back()^=1; // Valid CRC, bad zlib.
            chunk(tag,std::move(b));
        }
    }
    chunk("IEND",{});
    return result;
}
void apng(){
    const auto src=bench::encode::make(15);
    bool partial=false;
    for(bool blend:{false,true}){
        auto plain=decode_apng(png_loops(src,1,blend,false));
        auto movie=prepare_apng_viewer(png_loops(src,2,blend,false),partial);
        check(!partial&&movie.frames.size()==24&&movie.frames.back().stream,"APNG stream");
        compare(ViewerPlayback(std::move(movie)),ViewerPlayback(std::move(plain)),24);
    }
    ApngPlayback damaged(prepare_apng_viewer(png_loops(src,2,true,true),partial));
    for(int i=0;i<4;++i)check(damaged.advance(),"APNG prefix");
    auto previous=damaged.image().pixels;
    bool stopped=false;
    try{damaged.advance();}catch(const std::runtime_error&){stopped=true;}
    check(stopped&&damaged.index()==4&&previous==damaged.image().pixels,"failed frame disposal");
}
void vectors(){
    auto data=[](std::string_view text){return Bytes(text.begin(),text.end());};
    auto b=data(R"({"w":16,"h":16,"fr":30,"ip":0,"op":4,"layers":[
      {"ty":1,"sw":16,"sh":16,"sc":"#ff0000","ip":0,"op":2},
      {"ty":1,"sw":16,"sh":16,"sc":"#00ff00","ip":2,"op":4}]})");
    ScenePlayback cached(b);
    ScopedDecodePolicy policy({true,true});
    ScenePlayback plain(b);
    auto start=cached.image().pixels;
    for(unsigned i=1;i<17;++i){
        check(cached.advance()&&plain.advance(),"vector advance");
        check(plain.image().pixels==cached.image().pixels&&cached.index()==i%4&&
              cached.completed_plays()==i/4&&cached.unchanged()==bool(i%2),"vector loop");
        if(i==2)check(start!=cached.image().pixels,"vector change");
    }
    auto svg=data(R"(<svg width="3" height="1"><rect width="1" height="1">
      <set attributeName="fill" begin=".12s" to="red"/></rect></svg>)");
    Image raster;
    SvgAssets assets;
    bool animated=false;
    read_svg(svg,&raster,0,0,&animated,&assets);
    check(animated,"timed SVG");
    SvgPlayback timed(svg,std::move(raster),std::move(assets));
    auto first=timed.image().pixels;
    check(timed.advance()&&timed.unchanged()&&timed.advance()&&timed.unchanged()&&
          timed.advance()&&!timed.unchanged()&&first!=timed.image().pixels,"SVG hold boundary");
}
}
int main()try{vectors();gif();webp();apng();}
catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
