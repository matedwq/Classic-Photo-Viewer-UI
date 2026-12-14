#include "av1_wiener.hpp"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string_view>
namespace {
using namespace cpv;
void check(bool b){if(!b)throw std::runtime_error("AV1 Wiener test");}
template<class F>void reject(F f){try{f();}catch(const std::runtime_error&){return;}throw std::runtime_error("invalid Wiener accepted");}
void self_test(){
    for(unsigned d:{8u,10u,12u}){
        std::vector<std::uint16_t> a(14*14,static_cast<std::uint16_t>((1u<<d)-1));
        const std::array<int,6> c{-5,8,46,10,-23,-17};
        const auto v=av1_wiener_filter(a,8,8,d,false,c);
        check(v.size()==64&&std::all_of(v.begin(),v.end(),[&](auto x){return x==a[0];}));
        for(unsigned i=0;i<a.size();++i)a[i]=static_cast<std::uint16_t>((i*37)% (1u<<d));
        const auto id=av1_wiener_filter(a,8,8,d,false,{});
        for(unsigned y=0;y<8;++y)for(unsigned x=0;x<8;++x)check(id[y*8+x]==a[(y+3)*14+x+3]);
        reject([&]{av1_wiener_filter(a,8,8,d,true,c);});
        reject([&]{av1_wiener_filter(a,9,8,d,false,c);});
        a[0]=65535;reject([&]{av1_wiener_filter(a,8,8,d,false,c);});
    }
}
void vectors(const char* in,const char* out){
    std::ifstream src(std::filesystem::path(in),std::ios::binary);
    std::ofstream dst(std::filesystem::path(out),std::ios::binary|std::ios::trunc);
    check(bool(src)&&bool(dst));unsigned d,w,h,chroma,edges,count=0;
    while(src>>d){
        check(bool(src>>w>>h>>chroma>>edges)&&(d==8||d==10||d==12)&&w&&w<=384&&h&&h<=64&&chroma<=1&&edges<16&&!(h<6&&(edges&8)));
        std::array<int,6> c{};for(auto& x:c)check(bool(src>>x));
        std::vector<std::uint16_t> raw(std::size_t(w+6)*(h+6)),halo(raw.size());
        for(auto& x:raw){unsigned v;check(bool(src>>v)&&v<(1u<<d));x=static_cast<std::uint16_t>(v);}
        // At a stripe boundary the outermost of three rows repeats the
        // second row. At picture boundaries all missing rows/columns repeat
        // the nearest pixel. Reference uses separate saved top/bottom rows.
        for(int y=-3;y<int(h)+3;++y)for(int x=-3;x<int(w)+3;++x){
            int yy=y,xx=x;
            if(y<0)yy=(edges&4)?std::max(-2,y):0;
            if(y>=int(h))yy=(edges&8)?std::min(int(h)+1,y):int(h)-1;
            if(x<0&&!(edges&1))xx=0;
            if(x>=int(w)&&!(edges&2))xx=int(w)-1;
            halo[std::size_t(y+3)*(w+6)+x+3]=raw[std::size_t(yy+3)*(w+6)+xx+3];
        }
        const auto v=av1_wiener_filter(halo,w,h,d,chroma!=0,c);
        dst<<"W";for(auto x:v)dst<<' '<<x;dst<<'\n';++count;
    }
    check(src.eof()&&count&&bool(dst));
}
}
int main(int argc,char** argv){try{self_test();if(argc==4&&std::string_view(argv[1])=="--external-vectors")vectors(argv[2],argv[3]);else check(argc==1);
    std::cout<<"AV1 native Wiener separable kernel PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
