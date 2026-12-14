#include "av1_deblock.hpp"
#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
namespace {
using namespace cpv;
void check(bool v){if(!v)throw std::runtime_error("AV1 deblock test");}
template<class F>void reject(F f){try{f();}catch(const std::runtime_error&){return;}throw std::runtime_error("invalid deblock accepted");}
void self_test(){
    auto t=av1_deblock_thresholds(63,0);check(t.edge==193&&t.interior==63&&t.hev==3);
    t=av1_deblock_thresholds(63,7);check(t.edge==132&&t.interior==2&&t.hev==3);
    std::array<std::uint16_t,256> a{};a.fill(128);
    const auto orig=a;
    av1_deblock_edge(a,16,16,16,8,4,Av1DeblockEdge::vertical,8,16,63,0);check(a==orig);
    for(unsigned y=0;y<16;++y)for(unsigned x=8;x<16;++x)a[y*16+x]=140;
    const auto step=a;
    av1_deblock_edge(a,16,16,16,8,4,Av1DeblockEdge::vertical,8,4,0,0);check(a==step);
    av1_deblock_edge(a,16,16,16,8,4,Av1DeblockEdge::vertical,8,4,63,0);
    check(a[4*16+7]>128&&a[4*16+8]<140&&a[3*16+7]==128);
    reject([&]{av1_deblock_edge(a,16,16,16,1,4,Av1DeblockEdge::vertical,8,16,63,0);});
    reject([&]{av1_deblock_edge(a,16,16,16,8,4,Av1DeblockEdge::vertical,9,16,63,0);});
    reject([&]{av1_deblock_thresholds(64,0);});
    reject([&]{av1_deblock_thresholds(1,8);});
    a[7*16+8]=65535;const auto bad=a;
    reject([&]{av1_deblock_edge(a,16,16,16,8,4,Av1DeblockEdge::vertical,8,4,63,0);});check(a==bad);
}
void vectors(const char* in,const char* out){
    std::ifstream src(std::filesystem::path(in),std::ios::binary);
    std::ofstream dst(std::filesystem::path(out),std::ios::binary|std::ios::trunc);
    check(bool(src)&&bool(dst));
    unsigned d,w,l,s,dir,count=0;
    while(src>>d){
        check(bool(src>>w>>l>>s>>dir)&&dir<=1&&(d==8||d==10||d==12));
        std::array<std::uint16_t,20*20> a{};a.fill(65535);
        auto idx=[&](unsigned k,unsigned j){return dir?(j+2)*20+k+2:(k+2)*20+j+2;};
        for(unsigned k=0;k<4;++k)for(unsigned j=0;j<16;++j){
            unsigned v;check(bool(src>>v)&&v<(1u<<d));a[idx(k,j)]=static_cast<std::uint16_t>(v);
        }
        const auto orig=a;
        av1_deblock_edge(a,20,20,20,dir?2:10,dir?10:2,
            dir?Av1DeblockEdge::horizontal:Av1DeblockEdge::vertical,d,w,l,s);
        for(unsigned i=0;i<a.size();++i)if(orig[i]==65535)check(a[i]==65535);
        const auto t=av1_deblock_thresholds(l,s);
        dst<<"B "<<t.edge<<' '<<t.interior<<' '<<t.hev;
        for(unsigned k=0;k<4;++k)for(unsigned j=0;j<16;++j)dst<<' '<<a[idx(k,j)];
        dst<<'\n';++count;
    }
    check(src.eof()&&count&&bool(dst));
}
}
int main(int argc,char** argv){try{self_test();if(argc==4&&std::string_view(argv[1])=="--external-vectors")vectors(argv[2],argv[3]);else check(argc==1);
    std::cout<<"AV1 Deblock kernel threshold, extent and clipping PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
