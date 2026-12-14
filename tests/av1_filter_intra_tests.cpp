#include "av1_filter_intra.hpp"
#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
namespace {
using cpv::av1_predict_filter_intra;
void check(bool v){if(!v)throw std::runtime_error("AV1 filter intra check");}
template<class F>void reject(F f){try{f();}catch(const std::runtime_error&){return;}throw std::runtime_error("invalid filter intra accepted");}
void self_test(){
    std::array<std::uint16_t,32> top{},left{};
    std::array<std::uint16_t,1025> out{},other{};
    unsigned blocks=0;
    for(unsigned d:{8u,10u,12u})for(unsigned w:{4u,8u,16u,32u})for(unsigned h:{4u,8u,16u,32u}){
        if(std::max(w,h)>4*std::min(w,h))continue;
        auto t=std::span(top).first(w),l=std::span(left).first(h),o=std::span(out).first(w*h);
        const auto max=static_cast<std::uint16_t>((1u<<d)-1);
        for(unsigned m=0;m<5;++m){
            for(auto v:{std::uint16_t(0),std::uint16_t(max/2),max}){
                std::fill(t.begin(),t.end(),v);std::fill(l.begin(),l.end(),v);out.fill(65535);
                av1_predict_filter_intra(d,w,h,m,t,l,v,o);
                check(std::all_of(o.begin(),o.end(),[=](auto q){return q==v;}));
                check(out[w*h]==65535);++blocks;
            }
            for(unsigned x=0;x<w;++x)t[x]=x%2?max:0;
            for(unsigned y=0;y<h;++y)l[y]=y%2?0:max;
            out.fill(65535);other.fill(123);
            av1_predict_filter_intra(d,w,h,m,t,l,max,o);
            av1_predict_filter_intra(d,w,h,m,t,l,max,std::span(other).first(w*h));
            check(std::equal(o.begin(),o.end(),other.begin()));
            check(std::all_of(o.begin(),o.end(),[=](auto q){return q<=max;}));
            check(out[w*h]==65535&&other[w*h]==123);++blocks;
        }
    }
    auto t=std::span(top).first(4),l=std::span(left).first(4),o=std::span(out).first(16);
    std::fill(t.begin(),t.end(),0);std::fill(l.begin(),l.end(),0);
    reject([&]{av1_predict_filter_intra(9,4,4,0,t,l,0,o);});
    reject([&]{av1_predict_filter_intra(8,4,4,5,t,l,0,o);});
    reject([&]{av1_predict_filter_intra(8,4,4,0,t.first(3),l,0,o);});
    reject([&]{av1_predict_filter_intra(8,4,4,0,t,l,256,o);});
    reject([&]{av1_predict_filter_intra(8,4,4,0,t,l,0,o.first(15));});
    reject([&]{av1_predict_filter_intra(8,4,32,0,t,left,0,std::span(out).first(128));});
    reject([&]{av1_predict_filter_intra(8,64,4,0,t,l,0,o);});
    t[0]=256;reject([&]{av1_predict_filter_intra(8,4,4,0,t,l,0,o);});t[0]=0;
    // First group, mode 1, all taps except the first upper sample zero:
    // p1=16 => output 0 exactly 16; output 4 also 16.
    t[0]=16;
    av1_predict_filter_intra(8,4,4,1,t,l,0,o);
    check(o[0]==16&&o[4]==16);
    std::cout<<"AV1 filter intra: "<<blocks<<" constant/recursive blocks, bounds and saturation PASS\n";
}
void external(const char* in,const char* out){
    std::ifstream src(std::filesystem::path(in),std::ios::binary);
    std::ofstream dst(std::filesystem::path(out),std::ios::binary|std::ios::trunc);
    check(bool(src)&&bool(dst));
    std::array<std::uint16_t,32> t{},l{};
    std::array<std::uint16_t,1024> o{};
    unsigned d,w,h,m,c,n=0;
    while(src>>d){
        check(bool(src>>w>>h>>m>>c)&&w>=4&&w<=32&&h>=4&&h<=32&&c<=65535);
        for(unsigned i=0;i<w;++i){unsigned v;check(bool(src>>v)&&v<=65535);t[i]=static_cast<std::uint16_t>(v);}
        for(unsigned i=0;i<h;++i){unsigned v;check(bool(src>>v)&&v<=65535);l[i]=static_cast<std::uint16_t>(v);}
        auto block=std::span(o).first(w*h);
        av1_predict_filter_intra(d,w,h,m,std::span(t).first(w),std::span(l).first(h),static_cast<std::uint16_t>(c),block);
        dst<<"I";for(auto v:block)dst<<' '<<v;dst<<'\n';++n;
    }
    check(src.eof()&&n>0&&bool(dst));dst.close();check(bool(dst));
    std::cout<<"AV1 external filter intra: "<<n<<" blocks\n";
}
}
int main(int argc,char** argv){
    try{if(argc==4&&std::string(argv[1])=="--external-vectors")external(argv[2],argv[3]);
        else{check(argc==1);self_test();}return 0;}
    catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
