#include "av1_palette_prediction.hpp"
#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
namespace {
using namespace cpv;
void check(bool v){if(!v)throw std::runtime_error("AV1 palette prediction check");}
template<class F>void reject(F f){try{f();}catch(const std::runtime_error&){return;}throw std::runtime_error("invalid palette accepted");}
void self_test(){
    std::array<std::uint16_t,4097> dst{};
    unsigned count=0;
    for(unsigned d:{8u,10u,12u})for(unsigned n=2;n<=8;++n)
      for(unsigned w:{4u,8u,16u,32u,64u})for(unsigned h:{4u,8u,16u,32u,64u}){
        if(std::max(w,h)>4*std::min(w,h))continue;
        std::vector<unsigned> colors(n);
        const unsigned mx=(1u<<d)-1;
        for(unsigned i=0;i<n;++i)colors[i]=(n-1-i)*mx/(n-1);
        Av1PaletteMap m{w,h,std::max(4u,w/2),std::max(4u,h/2),std::vector<unsigned>(w*h)};
        for(unsigned y=0;y<h;++y)for(unsigned x=0;x<w;++x)
            m.indices[y*w+x]=(std::min(y,m.visible_height-1)*3+std::min(x,m.visible_width-1))%n;
        dst.fill(65535);
        av1_predict_palette(d,colors,m,0,0,w,h,std::span(dst).first(w*h));
        for(unsigned i=0;i<w*h;++i)check(dst[i]==colors[m.indices[i]]);
        check(dst[w*h]==65535);
        std::array<std::uint16_t,16> part{};
        av1_predict_palette(d,colors,m,w-4,h-4,4,4,part);
        for(unsigned y=0;y<4;++y)for(unsigned x=0;x<4;++x)check(part[y*4+x]==dst[(h-4+y)*w+w-4+x]);
        ++count;
    }
    Av1Sequence s;s.depth=10;s.sx=s.sy=1;
    Av1LeafPrefix l;l.geometry={2,2,4,4,4,4,0};l.modes.has_chroma=1;
    l.modes.y_mode=l.modes.uv_mode=0;l.tools.y={100,300};l.tools.u={23,700};l.tools.v={900,17};
    l.maps.y={16,16,16,16,std::vector<unsigned>(256)};
    l.maps.uv={8,8,8,8,std::vector<unsigned>(64)};
    for(unsigned i=0;i<256;++i)l.maps.y.indices[i]=(i/16+i%16)%2;
    for(unsigned i=0;i<64;++i)l.maps.uv.indices[i]=(i/8+i%8)%2;
    for(unsigned plane=0;plane<3;++plane){
        const unsigned side=plane?8:16,origin=plane?1:2;
        Av1ResidualTx t{plane,origin+1,origin+1,0,1,1,side,side};
        auto o=std::span(dst).first(16);
        av1_predict_decoded_palette(s,l,t,o);
        const auto& colors=plane==0?l.tools.y:plane==1?l.tools.u:l.tools.v;
        for(unsigned y=0;y<4;++y)for(unsigned x=0;x<4;++x)check(o[y*4+x]==colors[(x+y)%2]);
    }
    auto& m=l.maps.uv;auto o=std::span(dst).first(16);
    dst.fill(65535);m.indices[3]=2;
    reject([&]{av1_predict_palette(10,l.tools.u,m,0,0,4,4,o);});
    check(std::all_of(o.begin(),o.end(),[](auto v){return v==65535;}));
    m.indices[3]=1;
    reject([&]{av1_predict_palette(9,l.tools.u,m,0,0,4,4,o);});
    reject([&]{av1_predict_palette(10,l.tools.u,m,8,0,4,4,o);});
    reject([&]{av1_predict_palette(10,l.tools.u,m,0,0,4,4,o.first(15));});
    l.tools.u[0]=1024;reject([&]{av1_predict_palette(10,l.tools.u,m,0,0,4,4,o);});
    l.tools.u[0]=23;l.modes.use_intrabc=1;
    reject([&]{av1_predict_decoded_palette(s,l,{1,1,1,0,1,1,8,8},o);});
    std::cout<<"AV1 palette prediction: "<<count<<" full/padded and TX rectangle cases, shared UV and bounds PASS\n";
}
void external(const char* in,const char* out){
    std::ifstream src(std::filesystem::path(in),std::ios::binary);
    std::ofstream dst(std::filesystem::path(out),std::ios::binary|std::ios::trunc);
    check(bool(src)&&bool(dst));
    unsigned d,w,h,vw,vh,n,blocks=0;
    while(src>>d){
        check(bool(src>>w>>h>>vw>>vh>>n)&&w>=4&&w<=64&&h>=4&&h<=64&&n>=2&&n<=8);
        std::vector<unsigned> colors(n);Av1PaletteMap m{w,h,vw,vh,std::vector<unsigned>(w*h)};
        for(auto& v:colors)check(bool(src>>v));
        for(auto& v:m.indices)check(bool(src>>v));
        std::array<std::uint16_t,4096> pixels{};
        auto block=std::span(pixels).first(w*h);
        av1_predict_palette(d,colors,m,0,0,w,h,block);
        dst<<"P";for(auto v:block)dst<<' '<<v;dst<<'\n';++blocks;
    }
    check(src.eof()&&blocks>0&&bool(dst));dst.close();check(bool(dst));
    std::cout<<"AV1 external palette prediction: "<<blocks<<" blocks\n";
}
}
int main(int argc,char** argv){try{
    if(argc==4&&std::string(argv[1])=="--external-vectors")external(argv[2],argv[3]);
    else{check(argc==1);self_test();}return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
