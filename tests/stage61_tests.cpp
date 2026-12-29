#include "artwork_test_zip.hpp"
#include "decode_policy.hpp"
#include "image_decode.hpp"
#include "professional.hpp"
#include "scene.hpp"
#include "stage40_patterns.hpp"
#include "svg.hpp"
#include "thumbnail_decode.hpp"
#include <algorithm>
#include <bit>
#include <cstring>
#include <iostream>

namespace {
using namespace cpv;
using patterns::check;
void reject(const Bytes& b){
    try{auto s=parse_scene(b);s.poster(64);}
    catch(const std::runtime_error&){return;}
    throw std::runtime_error("unexpected acceptance");
}
Bytes gzip(const Bytes& doc){
    auto z=deflate::encode_zlib(doc);
    Bytes out{31,139,8,0,0,0,0,0,0,255};
    out.insert(out.end(),z.begin()+2,z.end()-4);
    word(out,crc(doc));word(out,unsigned(doc.size()));
    return out;
}
void vectors(){
    auto svg=bytes(R"svg(<svg width="8" height="2">
     <style>@keyframes fade {from {opacity:0} to {opacity:1}}
     .f {animation:1s linear infinite alternate fade}</style>
     <rect class="f" width="2" height="2" fill="red"/>
     <path d="M2 0H4V2H2Z" fill="lime"><animate attributeName="d" dur="1s" fill="freeze"
       from="M2 0H4V2H2Z" to="M6 0H8V2H6Z"/></path></svg>)svg");
    Image a;
    read_svg(svg,&a,0,500);
    check(a.pixels[3]>=127&&a.pixels[3]<=128&&!a.pixels[11]&&a.pixels[17]==255,"SMIL geometry and CSS opacity");
    auto packed=gzip(svg);
    auto s=parse_scene(packed);
    check(s.draw(12,0).pixels==s.draw(12,0).pixels,"SVGZ seek");
    read_svg(svg,&a,0,480);
    check(a.pixels==s.draw(12,0).pixels,"SVGZ source parity");
    auto blend=bytes(R"svg(<svg width="2" height="2"><defs>
      <filter id="fx"><feFlood flood-color="white"/>
      <feBlend in2="SourceGraphic" mode="difference"/></filter></defs>
      <rect width="2" height="2" fill="red" filter="url(#fx)"/></svg>)svg");
    read_svg(blend,&a,0);
    check(a.pixels[0]==255&&a.pixels[1]==255&&!a.pixels[2]&&a.pixels[3]==255,"difference blend");
    auto json=bytes(R"({"w":4,"h":4,"fr":25,"ip":0,"op":2,"layers":[{"ty":1,"sc":"#ffffff","sw":4,
    "sh":4,"ks":{},"ef":[{"ty":20,"ef":[{"v":{"k":[0,0,0]}},{"v":{"k":[0,1,0]}},{"v":{"k":100}}]}]}]})");
    auto pack=zip({{"manifest.json",bytes(R"({"animations":[{"id":"a"}]})")},{"animations/a.json",json}},true);
    for(auto& input:{json,gzip(json),pack}){
        ScenePlayback q(input);
        check(q.image().pixels[1]==255&&!q.image().pixels[0]&&!q.image().pixels[2]&&q.advance(),"tint");
    }
}
void svga(){
    auto json=bytes(R"({"movie":{"viewBox":{"width":4,"height":2},"fps":30,"frames":2},
      "sprites":[{"imageKey":"red.vector","frames":[{"alpha":1,"shapes":[
       {"type":"rect","args":{"width":2,"height":2},"styles":{"fill":[1,0,0,1]}}]},
       {"alpha":1,"transform":{"tx":2},"shapes":[{"type":"keep"}]}]}]})");
    auto file=zip({{"movie.spec",json}},true);
    auto a=parse_scene(file);
    check(a.info.format=="SVGA"&&a.frames==2&&a.delay(0)==33&&a.delay(1)==34,"SVGA time base");
    auto first=a.draw(0,0),next=a.draw(1,0);
    check(first.pixels[2]==255&&!first.pixels[11]&&next.pixels[10]==255&&!next.pixels[3],"SVGA retained shape");
    auto msg=[](Bytes& b,unsigned tag,const Bytes& v){
        b.push_back(std::uint8_t(tag*8+2));
        auto n=unsigned(v.size());
        while(n>=128){b.push_back(std::uint8_t(n|128));n>>=7;}
        b.push_back(std::uint8_t(n));b.insert(b.end(),v.begin(),v.end());
    };
    auto real=[](Bytes& b,unsigned tag,float v){
        b.push_back(std::uint8_t(tag*8+5));word(b,std::bit_cast<unsigned>(v));
    };
    Bytes movie,params,image,sprite,frame;
    msg(movie,1,bytes("2.1.0"));
    real(params,1,3);real(params,2,2);
    params.insert(params.end(),{24,25,32,2});msg(movie,2,params);
    msg(image,1,bytes("x"));msg(image,2,png());msg(movie,3,image);
    msg(sprite,1,bytes("x"));real(frame,1,1);
    msg(sprite,2,frame);msg(sprite,2,frame);msg(movie,4,sprite);
    auto z=deflate::encode_zlib(movie);
    ScenePlayback q(z);
    check(q.image().pixels[2]==255&&q.advance(),"SVGA raster and hold");
    check(decode_thumbnail(z,64).info.format=="SVGA","SVGA shell detection");
    z.back()^=1;reject(z);
    movie.push_back(0x80);reject(deflate::encode_zlib(movie));
    constexpr std::string_view needle="rect";
    auto pos=std::search(json.begin(),json.end(),needle.begin(),needle.end());
    check(pos!=json.end(),"test document");
    *pos='<';reject(zip({{"movie.spec",json}}));
    check(!scene_signature(deflate::encode_zlib(bytes("ordinary zlib payload"))),"false signature");
}
void mng(){
    Bytes file{138,77,78,71,13,10,26,10},header;
    for(unsigned n:{3,2,30,0,0,0,1})be(header,n);
    chunk(file,"MHDR",header);
    chunk(file,"DEFI",{0,1});
    Bytes region{0,1,0,1,0};
    for(unsigned n:{0,1,0,2})be(region,n);
    chunk(file,"CLIP",region);
    auto p=png();
    file.insert(file.end(),p.begin()+8,p.end());
    chunk(file,"MEND",{});
    auto im=parse_scene(file).draw(0,0);
    check(im.pixels[2]==255&&im.pixels[3]&&!im.pixels[11]&&!im.pixels[19],"MNG object clipping");
    Bytes jng{139,74,78,71,13,10,26,10},jh;
    be(jh,8);be(jh,8);jh.insert(jh.end(),{8,20,8,0,0,0,0,0});
    chunk(jng,"JHDR",jh);chunk(jng,"JDAT",jpeg(8,8));chunk(jng,"JSEP",{});
    auto truncated=jng;chunk(truncated,"IEND",{});reject(truncated);
    chunk(jng,"JDAT",jpeg(8,8));chunk(jng,"IEND",{});
    check(parse_scene(jng).draw(0,0).pixels[0]==128,"JNG dual rendition");
}
void gain(){
    for(bool scaled:{false,true}){
        auto data=patterns::gain(256);
        if(scaled){
            auto at=data.size()-258;
            data.erase(data.begin()+at+64,data.end()-2);
            const auto begin=10+((unsigned(data[57])<<16)|(unsigned(data[58])<<8)|data[59]);
            patterns::set(data,52,unsigned(data.size()-begin));
            for(size_t i=begin;i+9<data.size();++i)if(data[i]==255&&data[i+1]==192){
                patterns::set(data,unsigned(i+5),0x00800080);break;
            }
        }
        for(float exposure:{.25f,1.f,8.f}){
            std::vector<float> x,y;
            auto a=decode_hdr(data,{0,exposure,true,&x,4});
            ScopedDecodePolicy policy({true,true});
            auto b=decode_hdr(data,{0,exposure,true,&y,4});
            check(a.pixels==b.pixels&&x.size()==a.pixels.size()&&y.size()==x.size()&&
                  !std::memcmp(x.data(),y.data(),x.size()*sizeof(float)),"gain reference");
        }
    }
}
void rows(){
    for(auto stride:{513u,7681u,32768u,32769u}){
        Bytes input(stride*41);
        for(size_t i=0;i<input.size();++i)input[i]=std::uint8_t(i%stride);
        input[30*stride+stride-1]^=1;
        auto encoded=deflate::encode_zlib(input);
        unsigned count=0;
        bool same=false;
        deflate::inflate_zlib_rows(encoded,stride,41,[&](auto line){
            check(same==(stride<=32768&&count&&count!=30&&count!=31),"row comparison");
            check(!std::memcmp(line.data(),input.data()+count*stride,stride),"row content");
            ++count;
        },false,&same);
        check(count==41,"row count");
    }
}
}
int main()try{
    vectors();svga();mng();gain();rows();
    std::cout<<"Stage 61 vector, motion and gain-map checks passed\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
