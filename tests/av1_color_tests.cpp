#include "av1_color.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
namespace {
void check(bool b){if(!b)throw std::runtime_error("AV1 color assertion");}
template<class F>void reject(F f){try{f();}catch(const std::runtime_error&){return;}throw std::runtime_error("AV1 color accepted invalid");}
cpv::Av1NativeRaster raster(unsigned d,unsigned w,unsigned h,unsigned mono,unsigned sx,unsigned sy,unsigned matrix,unsigned range,unsigned loc){
    cpv::Av1NativeRaster r;r.sequence.depth=d;r.sequence.mono=mono;r.sequence.sx=sx;r.sequence.sy=sy;
    r.sequence.matrix=matrix;r.sequence.full_range=range;r.sequence.chroma_position=loc;r.plane_count=mono?1:3;
    for(unsigned p=0;p<r.plane_count;++p){auto& a=r.planes[p];const unsigned x=p?sx:0,y=p?sy:0;
        a.width=(w+x)>>x;a.height=(h+y)>>y;a.samples.resize(std::size_t(a.width)*a.height);}
    return r;
}
}
int main(int argc,char** argv){try{
    if(argc==4&&std::string(argv[1])=="--external-vectors"){
        std::ifstream in{std::filesystem::path(argv[2])};
        std::ofstream out{std::filesystem::path(argv[3]),std::ios::binary};check(bool(in)&&bool(out));
        unsigned d,w,h,mono,sx,sy,m,range,loc,count=0;
        while(in>>d>>w>>h>>mono>>sx>>sy>>m>>range>>loc){
            check((d==8||d==10||d==12)&&w&&h&&w<=1024&&h<=1024&&mono<=1&&sx<=1&&sy<=sx);
            auto r=raster(d,w,h,mono,sx,sy,m,range,loc);
            for(unsigned p=0;p<r.plane_count;++p)for(auto& v:r.planes[p].samples){unsigned a;check(bool(in>>a)&&a<(1u<<d));v=static_cast<std::uint16_t>(a);}
            auto im=cpv::av1_to_bgra(r);out.write(reinterpret_cast<const char*>(im.pixels.data()),static_cast<std::streamsize>(im.pixels.size()));++count;
        }
        check(in.eof()&&count&&bool(out));return 0;
    }
    check(argc==1);
    auto r=raster(8,1,1,0,0,0,0,1,0);r.planes[0].samples={17};r.planes[1].samples={21};r.planes[2].samples={233};
    check(cpv::av1_to_bgra(r).pixels==std::vector<std::uint8_t>({21,17,233,255}));
    auto a=raster(12,2,1,1,1,1,6,0,0);a.planes[0].samples={256,3760};
    check(cpv::av1_to_bgra(a).pixels==std::vector<std::uint8_t>({0,0,0,255,255,255,255,255}));
    r.sequence.transfer=16;reject([&]{cpv::av1_to_bgra(r);});r.sequence.transfer=2;
    r.grain_pending=true;reject([&]{cpv::av1_to_bgra(r);});r.grain_pending=false;
    r.planes[0].samples[0]=256;reject([&]{cpv::av1_to_bgra(r);});r.planes[0].samples[0]=17;
    r.sequence.matrix=10;reject([&]{cpv::av1_to_bgra(r);});
    auto re=raster(10,1,1,0,0,0,16,1,0);
    re.planes[0].samples={102};re.planes[1].samples={487};re.planes[2].samples={662};
    check(cpv::av1_to_bgra(re,true).pixels==std::vector<std::uint8_t>({40,90,190,255}));
    std::cout<<"AV1 SDR color conversion, identity, range and bounded rejection PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
