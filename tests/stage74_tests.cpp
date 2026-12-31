#include "benchmark_encode.hpp"
#include "diagnostic.hpp"
#include "gif_playback.hpp"
#include "thumbnail_decode.hpp"
#include "thumbnail_rows.hpp"
#include <fstream>
#include <iostream>
#include <stdexcept>

using namespace cpv;
namespace {
using Bytes=std::vector<std::uint8_t>;
using Colour=std::array<std::uint8_t,4>;
void check(bool ok,const char* what){if(!ok)throw std::runtime_error(what);}
void equal_bitmap(const ThumbnailBitmap& a,const ThumbnailBitmap& b){
    check(a.width==b.width&&a.height==b.height&&a.has_alpha==b.has_alpha&&
          a.pixels==b.pixels,"Thumbnail mismatch");
}
void poster(unsigned w,unsigned h,unsigned edge,bool dense=false){
    std::array<Colour,5> colors{{{0,0,0,255},{255,255,255,255},{3,111,13,255},
                                 {254,0,129,255},{40,222,1,255}}};
    Bytes indices(std::size_t(w)*h);
    for(unsigned y=0;y<h;++y){
        const auto line=y<h/3?0u:y<2*h/3?y:y/7;
        for(unsigned x=0;x<w;++x)
            indices[std::size_t(y)*w+x]=std::uint8_t(dense&&y==h-1?x%2:
                x==w-1?1:((x+line%29)/29+line)%5);
    }
    ThumbnailRows rows(w,h,edge,{},{});
    check(rows.try_indexed(indices,colors)!=dense,"Indexed admission");
    ScopedDecodePolicy reference({true,true});
    ThumbnailRows scalar(w,h,edge,{},{});
    check(!scalar.try_indexed(indices,colors),"Scalar override");
    Bytes line(4*w);
    for(unsigned y=0;y<h;++y){
        for(unsigned x=0;x<w;++x)
            std::memcpy(line.data()+4*x,colors[indices[std::size_t(y)*w+x]].data(),4);
        scalar.append<4,true>(line);
        if(dense)rows.append<4,true>(line);
    }
    equal_bitmap(rows.finish(),scalar.finish());
}
void binary_half(){
    constexpr unsigned w=514,h=302;
    std::array<Colour,256> colors;
    for(unsigned i=0;i<colors.size();++i)
        colors[i]={std::uint8_t(255-i),std::uint8_t(i*7),std::uint8_t(i),std::uint8_t(i%3?255:0)};
    Image image{w,h,Bytes(4*w*h)};
    Bytes indices(w*h);
    for(unsigned i=0;i<w*h;++i){
        indices[i]=std::uint8_t(i*(i/31+1));
        std::memcpy(image.pixels.data()+4*i,colors[indices[i]].data(),4);
    }
    ThumbnailRows rows(w,h,257,{},{});
    check(rows.try_indexed(indices,colors),"Binary alpha reduction");
    auto direct=rows.finish();
    {
        ScopedDecodePolicy scalar({true,true});
        equal_bitmap(direct,make_thumbnail(image,257));
    }
    ThumbnailRows shortTable(w,h,257,{},{});
    std::span<const Colour> p(colors.data(),3);
    check(!shortTable.try_indexed(indices,p),"Short palette bounds");
    std::fill(indices.begin(),indices.end(),0);
    colors[0][3]=128;
    check(!shortTable.try_indexed(indices,p),"Nonbinary alpha");
    colors[0][3]=0;
    check(shortTable.try_indexed(indices,p),"Transparent palette reduction");
    auto clear=shortTable.finish();
    check(clear.has_alpha&&std::all_of(clear.pixels.begin(),clear.pixels.end(),
          [](auto byte){return byte==0;}),"Hidden transparent colours");
}
void rejected(){
    Bytes data(512*257,0);
    std::array<Colour,2> p{{{1,3,9,255},{9,7,1,0}}};
    ThumbnailRows r(512,257,96,{},{});
    check(!r.try_indexed(data,p),"Transparent palette");
    p[1][3]=255;
    data.back()=2;
    check(!r.try_indexed(data,p),"Out-of-range entry");
    data.pop_back();
    check(!r.try_indexed(data,p),"Incomplete plane");
    data.push_back(1);
    ThumbnailRows small(512,257,400,{},{});
    check(!small.try_indexed(data,p),"Insufficient reduction");
    ThumbnailRows cancel(512,257,96,{}, {[](void*)noexcept{return true;},nullptr});
    try{cancel.try_indexed(data,p);}
    catch(const ThumbnailError& e){if(e.reason()==ThumbnailFailure::cancelled)return;}
    throw std::runtime_error("Cancellation lost");
}
void gif(){
    auto input=bench::encode::make(13);
    auto direct=decode_thumbnail(input,256);
    GifPlayback actual(decode_gif(input));
    bool partial=false;
    GifPlayback viewer(prepare_gif_viewer(input,partial));
    check(!partial,"Incomplete viewer animation");
    GifPlayback expected([&]{
        ScopedDecodePolicy scalar({true,true});
        equal_bitmap(direct.bitmap,decode_thumbnail(input,256).bitmap);
        return decode_gif(input);
    }());
    std::shared_ptr<const Image> saved;
    Bytes original;
    for(unsigned k=0;k<36;++k){
        check(expected.index()==actual.index()&&expected.index()==viewer.index()&&
              expected.delay_ms()==actual.delay_ms()&&expected.delay_ms()==viewer.delay_ms()&&
              expected.image().pixels==actual.image().pixels&&
              expected.image().pixels==viewer.image().pixels,"GIF playback");
        if(k==1){saved=actual.indexed_surface();if(saved)original=saved->pixels;}
        if(saved)check(saved->pixels==original,"Retained GIF frame was modified");
        check(actual.advance()&&viewer.advance(),"Truncated loop");
        ScopedDecodePolicy scalar({true,true});
        check(expected.advance(),"Truncated reference loop");
    }
}
void disposal(){
    Gif g;
    g.width=351;g.height=259;
    g.frames.emplace_back().transparent_index=1;
    GifCanvas automatic(g),reference(g);
    check(automatic.premultiplied(),"Transparent canvas");
    // Partial overlaps, disjoint rectangles, full clears, saved frames
    // and a keep between clears. Invisible palette samples carry colour.
    unsigned state=1;
    auto pick=[&](unsigned n){state=1664525u*state+1013904223u;return (state>>8)%n;};
    for(unsigned k=0;k<128;++k){
        if(k%31==0){automatic.reset();reference.reset();}
        GifFrame f;
        f.dispose=k%11==9?GifDispose::previous:k%11==8?GifDispose::keep:GifDispose::background;
        f.image.width=k%11==10?g.width:64+pick(220);
        f.image.height=k%11==10?g.height:64+pick(175);
        f.x=pick(1+g.width-f.image.width);
        f.y=pick(1+g.height-f.image.height);
        f.palette={Colour{1,2,5,255},Colour{13,17,19,0},Colour{0,0,0,0},Colour{81,90,250,255}};
        f.transparent_index=1;
        for(unsigned i=0;i<f.image.width*f.image.height;++i){
            auto v=pick(4);
            if(k&1)f.indices.push_back(std::uint8_t(v));
            else f.image.pixels.insert(f.image.pixels.end(),f.palette[v].begin(),f.palette[v].end());
        }
        const auto& shown=automatic.show(f);
        ScopedDecodePolicy slow({true,true});
        check(shown.pixels==reference.show(f).pixels,"Background disposal mismatch");
    }
    g.frames[0].transparent_index.reset();
    g.background=Colour{1,2,3,0};
    check(!GifCanvas(g).premultiplied(),"Hidden background RGB");
    g.background=Colour{1,2,3,127};
    check(!GifCanvas(g).premultiplied(),"Partial alpha background");
}
void diagnostics(){
    namespace fs=std::filesystem;
    const fs::path path="unlisted-stage74-private.bin";
    auto probe=[&](std::initializer_list<unsigned> prefix,std::string_view token){
        Bytes bytes(prefix.begin(),prefix.end());
        bytes.resize(128);
        std::ofstream out(path,std::ios::binary);
        out.write(reinterpret_cast<const char*>(bytes.data()),bytes.size());out.close();
        diagnostic::Progress progress;
        auto r=diagnostic::scan({path},progress);
        fs::remove(path);
        check(r.files==1&&r.failed==1&&r.thumbnail_failures==1&&!r.opened&&
              !r.text.contains("stage74-private")&&!r.text.contains(".bin"),"Report scope");
        check(r.text.contains(token),"Header identification");
        if(token!="Detected: UNKNOWN"){
            check(r.text.contains("Viewer code: UNSUPPORTED_FORMAT")&&
                  r.text.contains("Thumbnail code: UNSUPPORTED_FORMAT"),"Reason code");
        }
    };
    probe({'m','s','i','d',1,0,1,0,0,0,1,0,0,0,6,0,0,2,3,0,0,2,3},"Profile: MG2");
    probe({'m','s','i','d',3,0,26,113,1,3,0,0,0,0,0,0,0,40,0,0,0,0,0,0,0,6,0,0,2,3,0,0,2,3},"Profile: MG3");
    probe({0x65,2,1,2,4,4,0,0,4,5,0,0,3,254,0,3,0,1,0,64,0,64,0,25},"Profile: V2");
    probe({0,0,0,16,'e','c','w',' ',10,13,135,10,0,0,0,3,0,0,0,24,'f','t','y','p','e','c','w',' ',
           0,0,0,3,'e','c','w',' ','E','C','W','3'},"Profile: V3");
    probe({0x65,2,1,1,4,4},"Detected: UNKNOWN");
    probe({'m','s','i','d',3,0,26,113},"Detected: UNKNOWN");
    probe({0,0,0,16,'e','c','w',' ',10,13,135,10,0,0,0,3},"Detected: UNKNOWN");
}
}
int main(int argc,char** argv)try{
    if(argc==2){
        diagnostic::Progress progress;
        std::cout<<diagnostic::scan({argv[1]},progress).text;
        return 0;
    }
    diagnostics();
    for(unsigned edge:{1,96,128,256})poster(809,603,edge);
    poster(1921,1081,512);poster(2063,2051,1024);poster(899,1203,256);
    poster(783,515,128,true);
    binary_half();rejected();gif();disposal();
    std::cout<<"Exact indexed area, GIF surfaces and diagnostic controls passed\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
