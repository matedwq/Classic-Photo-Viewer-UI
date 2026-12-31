#include "artwork_test_zip.hpp"
#include "image_decode.hpp"
#include "decode_policy.hpp"
#include "scene.hpp"
#include "stage40_patterns.hpp"
#include "svg.hpp"
#include "thumbnail_decode.hpp"
#include <iostream>
namespace {
using namespace cpv;
using patterns::check;
void reject(const Bytes& b){
    try{auto s=parse_scene(b);s.draw(s.frames-1,0);}
    catch(const std::runtime_error&){return;}
    throw std::runtime_error("invalid scene accepted");
}
Bytes gzip(const Bytes& doc){
    auto z=deflate::encode_zlib(doc);
    Bytes out{31,139,8,0,0,0,0,0,0,255};
    out.insert(out.end(),z.begin()+2,z.end()-4);
    word(out,crc(doc));word(out,unsigned(doc.size()));
    return out;
}
void rows(){
    // More than sixteen slab handoffs with equal Sub rows, interleaved
    // changes and Up predictors. Cross-check the scalar path and Adler.
    for(unsigned channels:{3,4}){
        unsigned w=2049,h=1371,stride=1+w*channels;
        Bytes data(stride*h);
        for(unsigned y=0;y<h;++y){
            auto at=data.data()+size_t(stride)*y;
            at[0]=y%41==40?2:1;
            for(unsigned x=1;x<stride;++x)at[x]=uint8_t(x*13+y/47);
        }
        Bytes png{137,80,78,71,13,10,26,10},header;
        be(header,w);be(header,h);
        add(header,{8,uint8_t(channels==3?2:6),0,0,0});
        auto stream=deflate::encode_zlib(data);
        chunk(png,"IHDR",header);chunk(png,"IDAT",stream);chunk(png,"IEND",{});
        auto image=decode_image(png);
        auto thumb=decode_thumbnail(png,191).bitmap;
        {
            auto scalar=decode_policy;
            scalar.serial=scalar.scalar=true;
            ScopedDecodePolicy scope(scalar);
            check(decode_image(png).pixels==image.pixels,"PNG filtered slab");
            check(decode_thumbnail(png,191).bitmap.pixels==thumb.pixels,"PNG strip reduction");
        }
        stream.back()^=1;
        bool failed=false,repeated=false;
        try{deflate::inflate_zlib_rows(stream,stride,h,[](auto){},true,&repeated);}
        catch(const std::runtime_error&){failed=true;}
        check(failed,"PNG Adler after slab handoff");
    }
}
void graphics(){
    Bytes m{138,77,78,71,13,10,26,10},h;
    for(unsigned n:{3,1,25,0,0,0,1})be(h,n);
    chunk(m,"MHDR",h);
    auto object=[&](unsigned n,Bytes samples){
        chunk(m,"DEFI",{0,uint8_t(n),1,1});
        chunk(m,"IHDR",{0,0,0,1,0,0,0,1,8,6,0,0,0});
        chunk(m,"IDAT",deflate::encode_zlib(samples));
        chunk(m,"IEND",{});
    };
    object(1,{0,255,0,0,255});
    object(2,{0,0,255,0,255});
    chunk(m,"MOVE",{0,1,0,2,1,0,0,0,1,0,0,0,0});
    chunk(m,"SHOW",{0,1,0,2,6});
    chunk(m,"SHOW",{0,1,0,2,6});
    chunk(m,"SHOW",{0,2,0,1,6});
    auto patch=[&](Bytes& file,unsigned op,unsigned x,const Bytes& data){
        Bytes p{0,1,1,uint8_t(op)};
        if(op!=7){be(p,1);be(p,1);}
        if(op&&op!=7){be(p,x);be(p,0);}
        chunk(file,"DHDR",p);
        if(!data.empty())chunk(file,"IDAT",deflate::encode_zlib(data));
        chunk(file,"IEND",{});
    };
    auto bad=m;
    patch(bad,1,1,{0,1,0,0,0});chunk(bad,"MEND",{});reject(bad);
    chunk(m,"FRAM",{3});
    patch(m,1,0,{0,1,0,255,0});
    patch(m,5,0,{0,81});
    patch(m,3,0,{0,255,0,1});
    patch(m,2,0,{0,1});
    patch(m,6,0,{0,0,255,255});
    patch(m,4,0,{0,1,2,3,4});
    patch(m,0,0,{0,40,50,60,255});
    patch(m,7,0,{});
    chunk(m,"DISC",{0,2});
    chunk(m,"SHOW",{});
    chunk(m,"MEND",{});
    auto scene=parse_scene(m);
    check(scene.frames==12&&!scene.preview&&scene.delay(3)==40,"MNG object timing");
    const Bytes expected[]={
        {0,0,255,255},{0,255,0,255},{0,0,255,255},{255,0,0,255},{255,0,0,81},
        {0,0,255,81},{0,0,255,82},{255,255,0,82},{3,2,1,4},
        {60,50,40,255},{60,50,40,255},{60,50,40,255}};
    for(auto i:{0,1,2,3,4,5,6,7,8,9,10,11,4,9,0,1}){
        auto im=scene.draw(i,0);
        check(im.width==3&&!im.pixels[3]&&!im.pixels[11]&&
            std::equal(expected[i].begin(),expected[i].end(),im.pixels.begin()+4),"MNG delta or seek");
    }
    check(decode_thumbnail(m,64).bitmap.pixels[6]==255,"MNG thumbnail");
}
void jng(){
    Bytes wide{255,216},table(129,0);
    table[0]=16;table[1]=32;
    for(size_t i=4;i<table.size();i+=2)table[i]=1;
    marker(wide,0xdb,table);marker(wide,0xc1,Bytes{12,0,8,0,8,1,1,17,0});
    Bytes dc(18),ac(18);dc[1]=dc[17]=1;ac[1]=1;ac[0]=16;add(dc,ac);
    marker(wide,0xc4,dc);marker(wide,0xda,Bytes{1,1,0,0,63,0});add(wide,{0x5f,255,217});
    auto file=[&](bool dual,const Bytes& pixels){
        Bytes b{139,74,78,71,13,10,26,10};
        chunk(b,"JHDR",{0,0,0,8,0,0,0,8,8,uint8_t(dual?20:12),8,0,0,0,0,0});
        if(dual){chunk(b,"JDAT",jpeg(8,8));chunk(b,"JSEP",{});}
        chunk(b,"JDAT",pixels);chunk(b,"IEND",{});
        return b;
    };
    for(auto dual:{false,true}){
        auto b=file(dual,wide);
        auto im=parse_scene(b).draw(0,0);
        check(im.pixels[0]>=191&&im.pixels[0]<=192&&im.pixels[3]==255,"JNG extended IDCT");
        auto thumb=decode_thumbnail(b,4).bitmap;
        check(thumb.width==4&&thumb.pixels[0]==(dual?128:im.pixels[0]),"JNG poster");
    }
    reject(file(false,jpeg(8,8)));
    auto fallback=file(true,jpeg(8,8));
    check(parse_scene(fallback).draw(0,0).pixels[0]==128,"JNG fallback");
}
void svg(){
    auto data=bytes(R"svg(<svg width="10" height="2">
    <style>@keyframes fade {0%, 25% {opacity:0} 75%, 100% {opacity:1}}
    .a {animation:1s steps(4, end) infinite fade}</style>
    <rect class="a" width="1" height="2"/>
    <rect width="1" height="2" fill="blue"><animate attributeName="x" values="1;2;9" calcMode="paced" dur="1s"/></rect>
    <defs><mask id="m" opacity=".5" mask-type="alpha"><rect width="10" height="2"/>
    <rect width="10" height="2"/></mask></defs><rect x="8" width="2" height="2" mask="url(#m)"/>
    </svg>)svg");
    Image im;
    read_svg(data,&im,0,500);
    check(im.pixels[3]>=127&&im.pixels[3]<=128&&im.pixels[20]==255&&im.pixels[8]==0,"SVG keyframes and paced");
    check(im.pixels[35]>=127&&im.pixels[35]<=128,"SVG opacity on mask");
    auto packed=gzip(data);
    check(parse_scene(packed).draw(0,0).pixels[35]==im.pixels[35],"SVGZ mask");
    for(std::string mode:{"hue","saturation","luminosity","color"}){
        auto xml=bytes("<svg width='2' height='2'><defs><filter id='f'><feFlood flood-color='red'/>"
                 "<feBlend in2='SourceGraphic' mode='"+mode+"'/></filter></defs>"
                 "<rect width='2' height='2' fill='#808080' filter='url(#f)'/></svg>");
        read_svg(xml,&im,0,0);
        auto p=im.pixels.data();
        check(p[3]==255&&(mode=="color"?p[2]==255&&p[0]<90:p[0]==p[1]&&p[1]==p[2]),"SVG colour blend");
    }
}
void motion(){
    auto json=bytes(R"({"w":12,"h":12,"fr":10,"ip":0,"op":11,"layers":[{"ty":1,"sc":"#ffffff",
        "sw":2,"sh":2,"ks":{"p":{"a":1,"k":[{"t":0,"s":[0,0],"o":{"x":[0,0],"y":[0,0]},
        "i":{"x":[1,1],"y":[1,0]}},{"t":10,"s":[8,8]}]}}}]})");
    auto pack=zip({{"manifest.json",bytes(R"({"animations":[{"id":"a"}]})")},{"animations/a.json",json}},true);
    for(auto& data:{json,pack,gzip(json)}){
        auto im=parse_scene(data).draw(5,0);
        check(im.pixels[4*(12+4)+3]>240&&im.pixels[4*(48+4)+3]==0,"Lottie axis timing");
    }
    auto svga=zip({{"movie.spec",bytes(R"({"movie":{"viewBox":{"width":4,"height":2},"fps":30,"frames":3},
      "sprites":[{"imageKey":"r.vector","frames":[{"alpha":1,"shapes":[
       {"type":"rect","args":{"width":2,"height":2},"styles":{"fill":[1,0,0,1]}}]},
       {"alpha":1,"shapes":[{"type":"keep"}]},
       {"alpha":1,"transform":{"tx":2},"shapes":[{"type":"keep"}]}]}]})")}},true);
    auto s=parse_scene(svga);
    Image out;
    check(s.present(0,out)&&!s.present(1,out)&&s.present(2,out)&&s.present(1,out)&&!s.present(0,out),"SVGA seek");
    Bytes bpg{66,80,71,251,0,9,8,8,0,5,5,3,2,1,60,0,68,1,128,0,0,1,38,1,128,0,0,1,0,1,128};
    auto seq=parse_scene(bpg);
    check(seq.frames==2&&seq.durationNS[1]==16666667,"BPG TRAIL_N boundary");
    add(bpg,{0,0,1,2,1,128});
    check(parse_scene(bpg).frames==1,"BPG non-reference guard");
}
}
int main()try{
    graphics();jng();svg();motion();rows();
    std::cout<<"Stage 70 animation, vector and JNG checks passed\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
