#include "av1_deblock_map.hpp"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string_view>
namespace {
using namespace cpv;
void check(bool b){if(!b)throw std::runtime_error("AV1 deblock map test");}
template<class F>void reject(F f){try{f();}catch(const std::runtime_error&){return;}throw std::runtime_error("invalid deblock map accepted");}
void self_test(){
    Av1Sequence s;s.depth=8;s.mono=1;
    Av1FramePrefix f;f.mi_cols=4;f.mi_rows=2;
    Av1Quantization q;Av1FilterHeader h;h.levels={20,10,0,0};
    Av1FirstBlock b;
    check(av1_deblock_levels(s,f,q,h,b)==std::array<unsigned,4>{20,10,0,0});
    q.segmentation=1;q.feature_enabled[1]=1;q.feature_data[1]=-5;
    q.delta_lf_present=1;b.delta_lf[0]=50;h.delta_enabled=1;h.ref_delta[0]=-1;
    check(av1_deblock_levels(s,f,q,h,b)==std::array<unsigned,4>{56,58,0,0});
    f.intrabc=1;check(av1_deblock_levels(s,f,q,h,b)==std::array<unsigned,4>{});f.intrabc=0;
    q={};h.delta_enabled=0;
    Av1DeblockMap map(s,f,q,h);
    Av1LeafPrefix l;l.geometry={0,0,2,2,2,2,0};
    const Av1ResidualTx a{0,0,0,1,2,2,8,8};
    map.add(l,a);reject([&]{map.add(l,a);});reject([&]{map.finish();});
    l.geometry={0,2,2,2,2,2,0};
    for(unsigned y=0;y<2;++y)for(unsigned x=2;x<4;++x)
        map.add(l,{0,y,x,0,1,1,8,8});
    const auto edges=map.finish();check(edges.size()==6);
    for(const auto& e:edges){check(e.width==4&&e.plane==0);check(e.level==(e.edge==Av1DeblockEdge::vertical?20:10));}
    check(std::count_if(edges.begin(),edges.end(),[](auto e){return e.x==8&&e.edge==Av1DeblockEdge::vertical;})==2);
    reject([&]{map.finish();});
    std::cout<<"AV1 Deblock level clipping and TX boundary ownership PASS\n";
}
void vectors(const char* in,const char* out){
    std::ifstream src(std::filesystem::path(in),std::ios::binary);
    std::ofstream dst(std::filesystem::path(out),std::ios::binary|std::ios::trunc);
    check(bool(src)&&bool(dst));
    unsigned mono,disabled,seg,multi,ref_on,count=0;
    while(src>>mono){
        check(bool(src>>disabled>>seg>>multi>>ref_on));
        Av1Sequence s;s.mono=mono;Av1FramePrefix f;f.intrabc=disabled;
        Av1Quantization q;q.segmentation=seg;q.delta_lf_present=1;q.delta_lf_multi=multi;
        Av1FilterHeader h;h.delta_enabled=ref_on;
        Av1FirstBlock b;b.segment=seg?3:0;
        for(auto& v:h.levels)check(bool(src>>v));
        for(auto& v:b.delta_lf)check(bool(src>>v));
        for(unsigned i=0;i<4;++i){q.feature_enabled[b.segment*8+1+i]=seg;check(bool(src>>q.feature_data[b.segment*8+1+i]));}
        check(bool(src>>h.ref_delta[0]));
        const auto v=av1_deblock_levels(s,f,q,h,b);
        dst<<"L";for(auto n:v)dst<<' '<<n;dst<<'\n';++count;
    }
    check(src.eof()&&count&&bool(dst));
}
}
int main(int argc,char** argv){try{self_test();if(argc==4&&std::string_view(argv[1])=="--external-vectors")vectors(argv[2],argv[3]);else check(argc==1);return 0;}
catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
