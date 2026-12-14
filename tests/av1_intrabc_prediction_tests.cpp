#include "av1_intrabc_prediction.hpp"
#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>
namespace {
using namespace cpv;
void check(bool v){if(!v)throw std::runtime_error("AV1 IntraBC prediction check");}
template<class F>void reject(F f){try{f();}catch(const std::runtime_error&){return;}throw std::runtime_error("invalid IntraBC accepted");}
void self_test(){
    std::array<std::uint16_t,25> src{};
    std::array<std::uint16_t,17> out{};auto dst=std::span(out).first(16);
    for(unsigned i=0;i<src.size();++i)src[i]=static_cast<std::uint16_t>(i);
    out.fill(65535);
    av1_predict_intrabc_samples(8,4,4,0,0,src,5,dst);
    check(dst[0]==0&&dst[15]==18&&out[16]==65535);
    av1_predict_intrabc_samples(8,4,4,1,0,src,5,dst);check(dst[0]==1&&dst[15]==19);
    av1_predict_intrabc_samples(8,4,4,0,1,src,5,dst);check(dst[0]==3&&dst[15]==21);
    av1_predict_intrabc_samples(8,4,4,1,1,src,5,dst);check(dst[0]==3&&dst[15]==21);
    out.fill(65535);src[24]=256;
    reject([&]{av1_predict_intrabc_samples(8,4,4,1,1,src,5,dst);});check(out[0]==65535);
    src[24]=24;
    reject([&]{av1_predict_intrabc_samples(8,4,4,1,1,std::span(src).first(24),5,dst);});
    reject([&]{av1_predict_intrabc_samples(9,4,4,0,0,src,5,dst);});
    Av1Sequence s;s.depth=10;s.sx=s.sy=1;
    Av1LeafPrefix l;l.geometry={33,17,1,1,1,1,0};l.modes.use_intrabc=1;l.modes.has_chroma=1;
    l.displacement={-1016,-8};
    // Luma origin (68,132), source (67,5); shared UV origin (32,64),
    // source (31,0) plus half-sample phases in both directions.
    auto a=av1_intrabc_prediction_params(s,l,0,0,0,512,256);
    check(a.x==68&&a.y==132&&a.source_x==67&&a.source_y==5&&!a.half_x&&!a.half_y);
    a=av1_intrabc_prediction_params(s,l,1,0,0,256,128);
    check(a.x==32&&a.y==64&&a.source_x==31&&a.source_y==0&&a.w==4&&a.h==4&&a.half_x&&a.half_y);
    std::vector<std::uint16_t> raster(260*128);
    std::vector<std::uint8_t> ready(64*32,1);
    for(unsigned y=0;y<128;++y)for(unsigned x=0;x<256;++x)raster[y*260+x]=static_cast<std::uint16_t>((x+y*3)%1024);
    Av1PredictionPlane p{raster,256,128,260,ready,0,0,256,128,{}};
    av1_predict_decoded_intrabc(p,s,l,1,dst);
    check(dst[0]==33&&dst[15]==45);
    ready[8]=0; // fractional right extension crosses a 4x4 cell
    reject([&]{av1_predict_decoded_intrabc(p,s,l,1,dst);});
    ready[8]=1;l.displacement={0,0};
    reject([&]{av1_predict_decoded_intrabc(p,s,l,1,dst);});
    std::cout<<"AV1 IntraBC integer/half-sample prediction, shared chroma, readiness and bounds PASS\n";
}
// Replay independent pre-residual source samples using the decoded geometry.
void real(const char* in,const char* out){
    std::ifstream f(std::filesystem::path(in),std::ios::binary);
    std::ofstream o(std::filesystem::path(out),std::ios::binary|std::ios::trunc);
    check(bool(f)&&bool(o));unsigned plane,r,c,d,sx,sy,x,y,w,h,rx,ry,hx,hy,n=0;
    while(f>>plane){
        unsigned ssx,ssy,sb,bw,bh,ch,x0,y0,x1,y1;int dy,dx;
        check(bool(f>>r>>c>>d>>sx>>sy>>x>>y>>w>>h>>rx>>ry>>hx>>hy
                     >>ssx>>ssy>>sb>>bw>>bh>>ch>>dy>>dx>>x0>>y0>>x1>>y1));
        check(plane<=2&&ssx<=1&&ssy<=ssx&&sb<=1&&ch<=1&&bw&&bh&&bw<=32&&bh<=32&&
              x1<=4096&&y1<=4096&&x1&&y1&&std::size_t(x1)*y1<=4194304&&
              (x1|y1)%4==0&&hx<=1&&hy<=1&&w<=128&&h<=128);
        Av1Sequence s;s.depth=d;s.sx=ssx;s.sy=ssy;s.sb128=sb;
        Av1LeafPrefix l;l.geometry={r,c,bw,bh,bw,bh,0};
        l.modes.use_intrabc=1;l.modes.has_chroma=ch;l.displacement={dy,dx};
        check(sx==(plane?ssx:0)&&sy==(plane?ssy:0));
        const auto a=av1_intrabc_prediction_params(s,l,plane,x0,y0,x1,y1);
        check(a.x==x&&a.y==y&&a.w==w&&a.h==h&&a.source_x==rx&&a.source_y==ry&&
              a.half_x==bool(hx)&&a.half_y==bool(hy));
        const unsigned stride=x1+3;
        std::vector<std::uint16_t> raster(std::size_t(stride)*y1,65535),dst(w*h);
        std::vector<std::uint8_t> ready(std::size_t(x1/4)*(y1/4),0);
        // The audit independently checks prior native leaf coverage. Only the
        // actual borrowed source rectangle is populated in this replay plane.
        for(unsigned j=0;j<h+hy;++j)for(unsigned i=0;i<w+hx;++i){
            unsigned v;check(bool(f>>v)&&v<(1u<<d));
            raster[std::size_t(ry+j)*stride+rx+i]=static_cast<std::uint16_t>(v);
            ready[std::size_t((ry+j)/4)*(x1/4)+(rx+i)/4]=1;
        }
        Av1PredictionPlane p{raster,x1,y1,stride,ready,x0,y0,x1,y1,{}};
        av1_predict_decoded_intrabc(p,s,l,plane,dst);
        o<<"B";for(auto v:dst)o<<' '<<v;o<<'\n';++n;
    }
    check(f.eof()&&n&&bool(o));o.close();check(bool(o));
    std::cout<<"AV1 real IntraBC replay: "<<n<<" blocks\n";
}
void external(const char* in,const char* out){
    std::ifstream f(std::filesystem::path(in),std::ios::binary);
    std::ofstream o(std::filesystem::path(out),std::ios::binary|std::ios::trunc);
    check(bool(f)&&bool(o));unsigned d,w,h,hx,hy,n=0;
    while(f>>d){
        check(bool(f>>w>>h>>hx>>hy)&&w>=4&&w<=128&&h>=4&&h<=128&&hx<=1&&hy<=1);
        const unsigned sw=w+hx,sh=h+hy,stride=sw+3;
        std::vector<std::uint16_t> src(stride*sh,65535),dst(w*h);
        for(unsigned y=0;y<sh;++y)for(unsigned x=0;x<sw;++x)check(bool(f>>src[y*stride+x]));
        av1_predict_intrabc_samples(d,w,h,hx!=0,hy!=0,src,stride,dst);
        o<<"B";for(auto v:dst)o<<' '<<v;o<<'\n';++n;
    }
    check(f.eof()&&n&&bool(o));o.close();check(bool(o));
    std::cout<<"AV1 external IntraBC prediction: "<<n<<" blocks\n";
}
}
int main(int argc,char** argv){try{
    if(argc==4&&std::string(argv[1])=="--external-vectors")external(argv[2],argv[3]);
    else if(argc==4&&std::string(argv[1])=="--real-intrabc")real(argv[2],argv[3]);
    else{check(argc==1);self_test();}return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
