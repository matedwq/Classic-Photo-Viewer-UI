#include "av1_cfl_prediction.hpp"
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
void check(bool b){if(!b)throw std::runtime_error("AV1 CfL check");}
template<class F>void reject(F f){try{f();}catch(const std::runtime_error&){return;}throw std::runtime_error("invalid CfL accepted");}
void self_test(){
    std::array<std::uint16_t,64> y{};std::array<std::int16_t,16> a{};
    std::array<std::uint16_t,17> out{};auto dst=std::span(out).first(16);
    for(unsigned d:{8u,10u,12u})for(unsigned sx:{0u,1u})for(unsigned sy=0;sy<=sx;++sy){
        y.fill(static_cast<std::uint16_t>((1u<<d)-1));
        av1_cfl_ac(d,sx,sy,4,4,4,4,y,4u<<sx,a);
        check(std::all_of(a.begin(),a.end(),[](auto v){return v==0;}));
        out.fill(65535);av1_predict_cfl(d,4,4,-16,a,{},{},dst);
        check(std::all_of(dst.begin(),dst.end(),[=](auto v){return v==(1u<<(d-1));}));
        check(out[16]==65535);
    }
    for(unsigned i=0;i<16;++i)y[i]=static_cast<std::uint16_t>(i);
    av1_cfl_ac(8,0,0,4,4,4,4,y,4,a);
    check(a[0]==-60&&a[15]==60);
    av1_predict_cfl(8,4,4,16,a,{},{},dst);check(dst[0]==113&&dst[15]==143);
    a.fill(0);a[0]=-32;a[1]=32;
    av1_predict_cfl(8,4,4,1,a,{},{},dst);check(dst[0]==127&&dst[1]==129);
    a[0]=-2040;a[1]=2040;av1_predict_cfl(8,4,4,16,a,{},{},dst);check(dst[0]==0&&dst[1]==255);
    std::array<std::uint16_t,4> top{0,0,0,1},left{1,1,1,0};
    av1_predict_cfl(8,4,4,0,a,top,left,dst);check(dst[0]==1&&dst[15]==1);
    out.fill(65535);a[0]=2041;reject([&]{av1_predict_cfl(8,4,4,0,a,top,left,dst);});check(out[0]==65535);
    reject([&]{av1_cfl_ac(8,0,1,4,4,4,4,y,4,a);});
    reject([&]{av1_cfl_ac(8,1,1,4,4,4,4,std::span(y).first(63),8,a);});
    reject([&]{av1_cfl_ac(8,0,0,4,4,0,4,y,4,a);});
    reject([&]{av1_predict_cfl(8,4,4,17,a,{},{},dst);});
    std::cout<<"AV1 CfL AC, DC, signed rounding, clipping and bounds PASS\n";
}
void external(const char* in,const char* out){
    std::ifstream f(std::filesystem::path(in),std::ios::binary);
    std::ofstream o(std::filesystem::path(out),std::ios::binary|std::ios::trunc);
    check(bool(f)&&bool(o));
    unsigned d,sx,sy,w,h,vw,vh,mode,count=0;int alpha;
    while(f>>d){
        check(bool(f>>sx>>sy>>w>>h>>vw>>vh>>mode>>alpha)&&sx<=1&&sy<=sx&&w>=4&&w<=32&&h>=4&&h<=32&&vw>=4&&vw<=w&&vh>=4&&vh<=h&&mode<4);
        const unsigned stride=vw<<sx;
        std::vector<std::uint16_t> y(stride*(vh<<sy)),top(w),left(h);
        for(auto& v:y)check(bool(f>>v));for(auto& v:top)check(bool(f>>v));for(auto& v:left)check(bool(f>>v));
        std::array<std::int16_t,1024> a{};std::array<std::uint16_t,1024> p{};
        auto ac=std::span(a).first(w*h);auto dst=std::span(p).first(w*h);
        av1_cfl_ac(d,sx,sy,w,h,vw,vh,y,stride,ac);
        av1_predict_cfl(d,w,h,alpha,ac,std::span(top).first(mode&1?w:0),std::span(left).first(mode&2?h:0),dst);
        o<<"C";for(auto v:ac)o<<' '<<v;for(auto v:dst)o<<' '<<v;o<<'\n';++count;
    }
    check(f.eof()&&count&&bool(o));o.close();check(bool(o));
    std::cout<<"AV1 external CfL: "<<count<<" blocks\n";
}
}
int main(int argc,char** argv){try{
    if(argc==4&&std::string(argv[1])=="--external-vectors")external(argv[2],argv[3]);
    else{check(argc==1);self_test();}return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
