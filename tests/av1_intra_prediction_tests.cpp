#include "av1_intra_prediction.hpp"
#include <algorithm>
#include <array>
#include <cstdint>
#include <fstream>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {
using cpv::Av1BasicPred;
using cpv::av1_predict_basic;
void check(bool ok){if(!ok)throw std::runtime_error("AV1 basic prediction check");}
template<class F> void reject(F f){try{f();}catch(const std::runtime_error&){return;}throw std::runtime_error("AV1 prediction accepted invalid input");}
void self_test(){
    std::array<std::uint16_t,64> top{},left{};
    std::array<std::uint16_t,4097> out{};
    unsigned blocks=0;
    for(unsigned d:{8u,10u,12u})for(unsigned w:{4u,8u,16u,32u,64u})for(unsigned h:{4u,8u,16u,32u,64u}){
        if(std::max(w,h)>4*std::min(w,h))continue;
        auto t=std::span(top).first(w),l=std::span(left).first(h),o=std::span(out).first(w*h);
        const auto max=static_cast<std::uint16_t>((1u<<d)-1);
        for(auto v:{std::uint16_t(0),std::uint16_t(max/2),max}){
            std::fill(t.begin(),t.end(),v);std::fill(l.begin(),l.end(),v);
            for(unsigned m=0;m<10;++m){
                out.fill(65535);
                av1_predict_basic(d,w,h,static_cast<Av1BasicPred>(m),t,l,v,o);
                const auto want=m==3?std::uint16_t(1u<<(d-1)):v;
                check(std::all_of(o.begin(),o.end(),[=](auto q){return q==want;}));
                check(out[w*h]==65535);++blocks;
            }
        }
        for(unsigned x=0;x<w;++x)t[x]=static_cast<std::uint16_t>(x*max/(w-1));
        for(unsigned y=0;y<h;++y)l[y]=static_cast<std::uint16_t>((h-1-y)*max/(h-1));
        for(unsigned m:{4u,5u}){
            av1_predict_basic(d,w,h,static_cast<Av1BasicPred>(m),t,l,max/2,o);
            for(unsigned y=0;y<h;++y)for(unsigned x=0;x<w;++x)check(o[y*w+x]==(m==4?t[x]:l[y]));
            ++blocks;
        }
    }
    auto t=std::span(top).first(4),l=std::span(left).first(4),o=std::span(out).first(16);
    std::fill(t.begin(),t.end(),0);std::fill(l.begin(),l.end(),0);
    reject([&]{av1_predict_basic(9,4,4,Av1BasicPred::dc,t,l,0,o);});
    reject([&]{av1_predict_basic(8,4,4,static_cast<Av1BasicPred>(10),t,l,0,o);});
    reject([&]{av1_predict_basic(8,4,4,Av1BasicPred::dc,t.first(3),l,0,o);});
    reject([&]{av1_predict_basic(8,4,4,Av1BasicPred::dc,t,l,256,o);});
    reject([&]{av1_predict_basic(8,4,4,Av1BasicPred::dc,t,l,0,o.first(15));});
    reject([&]{av1_predict_basic(8,4,32,Av1BasicPred::dc,t,std::span(left).first(32),0,std::span(out).first(128));});
    t[0]=256;reject([&]{av1_predict_basic(8,4,4,Av1BasicPred::dc,t,l,0,o);});t[0]=0;
    std::cout<<"AV1 basic prediction: "<<blocks<<" constant/directional blocks and bounds PASS\n";
}
void external(const char* in,const char* out){
    std::ifstream src(std::filesystem::path(in),std::ios::binary);
    std::ofstream dst(std::filesystem::path(out),std::ios::binary|std::ios::trunc);
    check(bool(src)&&bool(dst));
    std::array<std::uint16_t,64> t{},l{};
    std::array<std::uint16_t,4096> o{};
    unsigned d,w,h,m,c,n=0;
    while(src>>d){
        check(bool(src>>w>>h>>m>>c)&&w<=64&&h<=64&&c<=65535);
        for(unsigned i=0;i<w;++i){unsigned v;check(bool(src>>v)&&v<=65535);t[i]=static_cast<std::uint16_t>(v);}
        for(unsigned i=0;i<h;++i){unsigned v;check(bool(src>>v)&&v<=65535);l[i]=static_cast<std::uint16_t>(v);}
        auto block=std::span(o).first(w*h);
        av1_predict_basic(d,w,h,static_cast<Av1BasicPred>(m),std::span(t).first(w),
                          std::span(l).first(h),static_cast<std::uint16_t>(c),block);
        dst<<"P";for(auto v:block)dst<<' '<<v;dst<<'\n';++n;
    }
    check(src.eof()&&n>0&&bool(dst));dst.close();check(bool(dst));
    std::cout<<"AV1 external basic prediction: "<<n<<" blocks\n";
}
}
int main(int argc,char** argv){
    try{
        if(argc==4&&std::string(argv[1])=="--external-vectors")external(argv[2],argv[3]);
        else{check(argc==1);self_test();}
        return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
