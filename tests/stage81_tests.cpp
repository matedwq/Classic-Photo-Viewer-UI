#include "artwork_test_zip.hpp"
#include "image_decode.hpp"
#include "scene.hpp"
#include "stage40_patterns.hpp"
#include "svg.hpp"
#include "thumbnail_decode.hpp"
#include <iostream>
namespace {
using namespace cpv;
using patterns::check;

void clones(){
    Bytes m{138,77,78,71,13,10,26,10},h;
    for(unsigned n:{3,1,25,0,0,0,1})be(h,n);
    chunk(m,"MHDR",h);
    chunk(m,"FRAM",{3});
    chunk(m,"DEFI",{0,1,0,1});
    chunk(m,"IHDR",{0,0,0,1,0,0,0,1,8,6,0,0,0});
    chunk(m,"IDAT",deflate::encode_zlib(Bytes{0,255,0,0,255}));
    chunk(m,"IEND",{});
    auto bad=m;
    chunk(bad,"CLON",{0,1,0,1});
    chunk(bad,"MEND",{});
    bool rejected=false;
    try{parse_scene(bad);}catch(const std::runtime_error&){rejected=true;}
    check(rejected,"recursive clone");
    chunk(m,"CLON",{0,1,0,2,0,0,0,0,0,0,0,1,0,0,0,0});
    chunk(m,"CLON",{0,1,0,3,1,0,0,1,0,0,0,2,0,0,0,0});
    chunk(m,"DHDR",{0,1,0,0,0,0,0,1,0,0,0,1});
    chunk(m,"IPNG",{});
    chunk(m,"IDAT",deflate::encode_zlib(Bytes{0,0,0,255,255}));
    chunk(m,"IEND",{});
    chunk(m,"SHOW",{0,2});
    chunk(m,"CLON",{0,3,0,4,2,0,0,1,255,255,255,255,0,0,0,0});
    chunk(m,"MEND",{});
    auto scene=parse_scene(m);
    check(scene.frames==6&&!scene.preview,"MNG frames");
    for(auto i:{0,5,2,1,3,4,5,0}){
        auto im=scene.draw(i,0);
        const int x[]={0,1,2,0,1,1};
        const int channel=i==3||i==5?0:2;
        check(im.pixels[x[i]*4+channel]==255&&im.pixels[x[i]*4+3]==255,"MNG independent clone and shared delta");
    }
    check(decode_thumbnail(m,64).bitmap.pixels[2]==255,"MNG first revision");
}
void extended_jng(){
    // Each DC coefficient gives 3072. Final conversion should round to
    // 191, not the 192 produced by dropping four low bits before scaling.
    Bytes jpeg12{255,216},q(129,0);
    q[0]=16;q[1]=32;
    for(unsigned i=4;i<q.size();i+=2)q[i]=1;
    marker(jpeg12,0xdb,q);
    marker(jpeg12,0xc1,Bytes{12,0,8,0,8,3,'R',17,0,'G',17,0,'B',17,0});
    Bytes codes(18),ac(18);codes[1]=codes[17]=1;ac[0]=16;ac[1]=1;add(codes,ac);
    marker(jpeg12,0xc4,codes);
    marker(jpeg12,0xda,Bytes{3,'R',0,'G',0,'B',0,0,63,0});add(jpeg12,{0x49,0x7f,255,217});
    Bytes file{139,74,78,71,13,10,26,10};
    chunk(file,"JHDR",{0,0,0,8,0,0,0,8,14,12,8,0,8,0,0,0});
    chunk(file,"JDAT",jpeg12);
    Bytes scan(72,173);
    for(unsigned i=0;i<72;i+=9)scan[i]=0;
    chunk(file,"IDAT",deflate::encode_zlib(scan));chunk(file,"IEND",{});
    auto frame=parse_scene(file).draw(0,0);
    for(size_t i=0;i<frame.pixels.size();++i)
        check(frame.pixels[i]==(i%4==3?173:191),"12-bit JNG and lossless mask");
    check(decode_thumbnail(file,4).bitmap.pixels==make_thumbnail(frame,4).pixels,"JNG poster");
}
void vector_scene(){
    auto file=bytes(R"svg(<svg width="12" height="2">
      <defs><path id="p" d="M0 0L8 0"/>
      <mask id="m" color-interpolation="linearRGB"><rect width="12" height="2" fill="#808080"/></mask></defs>
      <style>rect[data-tone^='hot'] {fill:red}</style>
      <style>.cool {filter:invert(100%) opacity(50%)}</style>
      <rect class="cool" data-tone="hot2" width="2" height="2"/>
      <rect x="2" width="2" height="2" mask="url('#m')"/>
      <rect width="1" height="2" fill="blue"><animateMotion dur="1s" calcMode="linear"
         keyTimes="0;0.5;1" keyPoints="0;0.75;1"><mpath href="#p"/></animateMotion></rect></svg>)svg");
    Image im;
    read_svg(file,&im,0,500);
    auto& p=im.pixels;
    check(p[0]==255&&p[1]==255&&!p[2]&&p[3]==128,"CSS cascade and chained filters");
    check(p[11]>=54&&p[11]<=56,"linear luminance mask");
    check(p[24]==255&&p[27]==255&&!p[19],"motion path time mapping");
}
void effects(){
    auto t=bytes(R"({"w":4,"h":4,"fr":10,"ip":0,"op":2,"layers":[{"ty":1,"sc":"#ffffff",
      "sw":4,"sh":4,"ks":{},"ef":[{"ty":23,"ef":[{"v":{"k":[1,0,0]}},
      {"v":{"k":[0,1,0]}},{"v":{"k":[0,0,1]}},{"v":{"k":0}}]}]}]})");
    auto im=parse_scene(t).draw(1,0);
    check(!im.pixels[0]&&!im.pixels[1]&&im.pixels[2]==255&&im.pixels[3]==255,"Tritone highlight");
    auto pack=zip({{"manifest.json",bytes(R"({"animations":[{"id":"a"}]})")},
        {"a/a.json",bytes(R"({"w":4,"h":4,"fr":10,"ip":0,"op":2,
          "assets":[{"id":"img","w":4,"h":4,"u":"i/nested/","p":"tile.png"}],
          "layers":[{"ty":2,"refId":"img","ks":{}}]})")},{"i/nested/tile.png",png()}},true);
    auto svga=zip({{"movie.spec",bytes(R"({"movie":{"viewBox":{"width":4,"height":4},"fps":30,"frames":1},
      "images":{"k":"local/tile"},"sprites":[{"imageKey":"k","frames":[{"alpha":1,
      "layout":{"width":4,"height":4}}]}]})")},{"images/local/tile.png",png()}},true);
    for(auto& b:{pack,svga}){
        auto frame=parse_scene(b).draw(0,0);
        check(frame.width==4&&frame.height==4&&frame.pixels[3],"nested image resource");
        check(decode_thumbnail(b,4).bitmap.pixels==make_thumbnail(frame,4).pixels,"package poster");
    }
}
}
int main()try{
    clones();extended_jng();vector_scene();effects();
    std::cout<<"Stage 81 graphics and animation checks passed\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
