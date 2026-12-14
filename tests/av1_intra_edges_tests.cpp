#include "av1_intra_edges.hpp"
#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
namespace {
using cpv::av1_prepare_intra_edges;
using M=cpv::Av1PreparedMode;
void check(bool v){if(!v)throw std::runtime_error("AV1 edge check");}
template<class F>void reject(F f){try{f();}catch(const std::runtime_error&){return;}throw std::runtime_error("invalid edge input accepted");}
void self_test(){
    std::array<std::uint16_t,128> t{},l{};
    for(unsigned i=0;i<128;++i){t[i]=static_cast<std::uint16_t>(i+1);l[i]=static_cast<std::uint16_t>(i+20);}
    auto top=std::span(t).first(8),left=std::span(l).first(8);
    for(unsigned d:{8u,10u,12u}){
        unsigned mid=1u<<(d-1);
        auto a=av1_prepare_intra_edges(d,4,4,0,0,{}, {},0,false,false,false);
        check(a.mode==M::dc_mid);
        a=av1_prepare_intra_edges(d,4,4,9,0,{}, {},0,false,false,false);
        check(a.top[0]==mid-1&&a.left[0]==mid+1);
        a=av1_prepare_intra_edges(d,4,4,3,0,top,left,17,false,false,false);
        check(a.mode==M::zone1&&a.angle==45&&a.corner==17&&a.top[3]==4&&a.top[7]==4);
        a=av1_prepare_intra_edges(d,4,4,3,0,top,left,17,true,false,false);
        check(a.top[7]==8);
        a=av1_prepare_intra_edges(d,4,4,7,0,top,left,17,true,true,false);
        check(a.mode==M::zone3&&a.left[7]==27);
        a=av1_prepare_intra_edges(d,4,4,3,0,{},left,17,true,true,false);
        check(a.mode==M::vertical&&a.top[0]==20);
        a=av1_prepare_intra_edges(d,4,4,12,0,top,{},17,true,true,false);
        check(a.mode==M::vertical);
        a=av1_prepare_intra_edges(d,4,4,4,0,top.first(2),left.first(2),17,true,true,false);
        check(a.mode==M::zone2&&a.top[3]==2&&a.left[3]==21);
        a=av1_prepare_intra_edges(d,16,8,4,0,std::span(t).first(32),left,17,true,true,true);
        check(a.corner==(5*(1+20)+6*17+8)/16);
    }
    reject([&]{av1_prepare_intra_edges(9,4,4,0,0,top,left,0,false,false,false);});
    reject([&]{av1_prepare_intra_edges(8,4,4,3,4,top,left,0,false,false,false);});
    reject([&]{av1_prepare_intra_edges(8,4,4,14,0,top,left,0,false,false,false);});
    reject([&]{av1_prepare_intra_edges(8,4,4,0,0,top,left,256,false,false,false);});
    std::cout<<"AV1 edge preparation: boundary substitution, extension, mode and corner PASS\n";
}
void external(const char* in,const char* out){
    std::ifstream src(std::filesystem::path(in),std::ios::binary);
    std::ofstream dst(std::filesystem::path(out),std::ios::binary|std::ios::trunc);
    check(bool(src)&&bool(dst));
    std::array<std::uint16_t,128> t{},l{};
    unsigned d,w,h,m,ht,hl,tr,bl,filter,aw,ah,c,n=0;
    int delta;
    while(src>>d){
        check(bool(src>>w>>h>>m>>delta>>ht>>hl>>tr>>bl>>filter>>aw>>ah>>c)&&
            w>=4&&w<=64&&h>=4&&h<=64&&aw>0&&aw<=2*w&&ah>0&&ah<=2*h&&c<=65535&&
            ht<=1&&hl<=1&&tr<=1&&bl<=1&&filter<=1);
        for(unsigned i=0;i<aw;++i){unsigned v;check(bool(src>>v)&&v<=65535);t[i]=static_cast<std::uint16_t>(v);}
        for(unsigned i=0;i<ah;++i){unsigned v;check(bool(src>>v)&&v<=65535);l[i]=static_cast<std::uint16_t>(v);}
        const auto e=av1_prepare_intra_edges(d,w,h,m,delta,std::span(t).first(ht?aw:0),
            std::span(l).first(hl?ah:0),static_cast<std::uint16_t>(c),tr!=0,bl!=0,filter!=0);
        dst<<"E "<<static_cast<unsigned>(e.mode)<<' '<<e.angle<<' '<<e.corner;
        for(unsigned i=0;i<2*w;++i)dst<<' '<<e.top[i];
        for(unsigned i=0;i<2*h;++i)dst<<' '<<e.left[i];
        dst<<'\n';++n;
    }
    check(src.eof()&&n>0&&bool(dst));dst.close();check(bool(dst));
    std::cout<<"AV1 external edge preparation: "<<n<<" blocks\n";
}
}
int main(int argc,char** argv){
    try{if(argc==4&&std::string(argv[1])=="--external-vectors")external(argv[2],argv[3]);
        else{check(argc==1);self_test();}return 0;}
    catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
