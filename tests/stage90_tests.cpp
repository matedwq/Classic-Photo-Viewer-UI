#include "hevc_color.hpp"
#include "decode_policy.hpp"
#include "image_decode.hpp"
#include "raw_jpeg.hpp"
#include "scene.hpp"
#include "thumbnail_decode.hpp"
#include "vvc.hpp"
#include <algorithm>
#include <bit>
#include <fstream>
#include <iostream>
#include <iterator>
#include <source_location>
#include <stdexcept>
#include <string>
#include <string_view>

namespace {
using namespace cpv;
using Bytes=std::vector<std::uint8_t>;
void check(bool ok,std::source_location loc=std::source_location::current()){
    if(!ok)throw std::runtime_error("Stage 90 mismatch at line "+std::to_string(loc.line()));
}
template<class F> void reject(F f){
    try{f();}catch(const std::runtime_error&){return;}
    check(false);
}
void verify(const Bytes& input,unsigned side,std::uint64_t expected){
    auto frame=decode_vvc_intra(input,side*side);
    std::uint64_t hash=0;
    for(unsigned k=0;k<3;++k){
        check(frame.planes[k].samples.size()==(side*side>>(k?2:0)));
        for(auto v:frame.planes[k].samples)hash=hash*131+v;
    }
    check(hash==expected);
    bool preview=true;
    auto im=decode_for_viewer(input,preview);
    check(!preview&&im.width==side&&im.height==side);
    auto poster=decode_thumbnail(input,16);
    check(poster.info.path=="vvic-primary"&&poster.bitmap.width==16&&poster.bitmap.height==16);
    reject([&]{decode_vvc_intra(input,side*side-1);});
}
void intra(){
    // Original synthetic stills. Golden planar values also checked with an independent reader.
    struct Case{unsigned width;std::uint64_t hash;std::string_view hex;};
    static constexpr Case refs[]{
#include "stage90_vvc.inc"
    };
    auto nib=[](char v){return v>='a'?v-'a'+10:v-'0';};
    for(auto& ref:refs){
        Bytes input;
        for(std::size_t i=0;i<ref.hex.size();i+=2)
            input.push_back(std::uint8_t(nib(ref.hex[i])*16+nib(ref.hex[i+1])));
        verify(input,ref.width,ref.hash);
    }
}
void publicStill(const char* path){
    std::ifstream f(path,std::ios::binary);
    Bytes b{std::istreambuf_iterator<char>(f),{}};
    check(b.size()==666);
    verify(b,32,937365988959752030ull);
    while(!b.empty()){
        b.pop_back();
        reject([&]{decode_vvc_intra(b,1024);});
    }
}
void rawPair(){
    // Two 14-bit components with alternating +1 and -1 residuals.
    Bytes bytes{255,216,255,196,0,20,0,1};
    bytes.insert(bytes.end(),15,0);
    bytes.insert(bytes.end(),{1,255,195,0,14,14,0,128,1,0,2,0,17,0,1,17,0,
        255,218,0,10,2,0,0,1,0,1,0,0});
    bytes.insert(bytes.end(),128*128,0x41);
    bytes.insert(bytes.end(),{255,217});
    auto decode=[&]{return raw::lossless_jpeg(bytes,512,128,14,false,2);};
    auto values=decode();
    check(values[0]==8193&&values[1]==8191&&values[2]==8192&&values[3]==8192);
    {ScopedDecodePolicy policy({true,true});check(values==decode());}
    bytes.resize(bytes.size()-7);reject(decode);
}
Bytes board(unsigned loop,unsigned how){
    Bytes b{'R','I','V','E',7,0,0,0,1};
    auto real=[&](unsigned k,float x){
        b.push_back(std::uint8_t(k));
        auto v=std::bit_cast<std::uint32_t>(x);
        for(int i=0;i<4;++i)b.push_back(std::uint8_t(v>>(8*i)));
    };
    real(7,64);real(8,32);
    b.insert(b.end(),{0,3,5,0});real(13,12);real(14,16);
    b.insert(b.end(),{0,7,5,1});real(20,10);real(21,10);
    b.insert(b.end(),{0,20,5,1,0,18,5,3,37,0,0,255,255,0,
        31,56,30,57,6,59,std::uint8_t(loop),0,25,51,1,0,26,53,13,0,
        30,67,0,68,std::uint8_t(how)});
    real(70,12);
    b.insert(b.end(),{0,30,67,6});real(70,52);b.push_back(0);
    return b;
}
void rive(){
    auto b=board(1,1);
    auto s=parse_scene(b);
    check(s.frames==6&&s.info.format=="Rive"&&s.preview);
    auto first=s.draw(0,0),mid=s.draw(3,0);
    check(first.width==64&&first.height==32&&first.pixels!=mid.pixels);
    auto red=[](const Image& im,unsigned x){
        auto i=4*(16*im.width+x);
        return im.pixels[i+2]==255&&im.pixels[i+3]==255&&!im.pixels[i+1]&&!im.pixels[i];
    };
    check(red(first,12)&&!red(first,32)&&red(mid,32));
    check(parse_scene(board(1,0)).draw(3,0).pixels==first.pixels);
    auto back=parse_scene(board(2,1));
    check(back.frames==12&&back.draw(9,0).pixels==mid.pixels);
    ScenePlayback play(b);
    for(int i=0;i<6;++i)check(play.advance());
    check(play.index()==0&&play.completed_plays()==1);
    ScenePlayback held(board(1,0));
    check(held.advance()&&held.unchanged()&&held.image().pixels==first.pixels);
    for(int j=0;j<13;++j){
        check(play.image().pixels==s.draw(play.index(),0).pixels);
        check(play.advance());
    }
    auto once=parse_scene(board(0,1));
    check(once.frames==7&&red(once.draw(6,0),52));
    auto thumb=decode_thumbnail(b,16);
    check(thumb.bitmap.width==16&&thumb.bitmap.height==8);
    check(s.durationNS[0]+s.durationNS[1]+s.durationNS[2]==100000000);
    b.pop_back();reject([&]{parse_scene(b);});
    b=board(1,1);b[4]=8;reject([&]{parse_scene(b);});
}
}
int main(int argc,char** argv)try{
    intra();rawPair();rive();
    if(argc==2)publicStill(argv[1]);
    std::cout<<"Native VVC planes, lossless RAW and Rive timeline passed\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
