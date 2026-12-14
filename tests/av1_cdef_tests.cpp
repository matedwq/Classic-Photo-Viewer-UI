#include "av1_cdef.hpp"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string_view>
#include <vector>
namespace {
using namespace cpv;
void check(bool b){if(!b)throw std::runtime_error("AV1 CDEF test");}
template<class F>void reject(F f){try{f();}catch(const std::runtime_error&){return;}throw std::runtime_error("invalid CDEF accepted");}
void self_test(){
    std::array<std::uint16_t,64> a{};a.fill(128);
    const auto d=av1_cdef_direction(a,8);check(d.direction==0&&d.variance==0);
    for(unsigned y=0;y<8;++y)for(unsigned x=0;x<8;++x)a[y*8+x]=y*30;
    check(av1_cdef_direction(a,8).direction==2);
    std::array<std::uint16_t,144> halo{};halo.fill(128);
    auto v=av1_cdef_filter(halo,8,8,8,3,7,2,3);
    check(std::all_of(v.begin(),v.end(),[](auto x){return x==128;}));
    halo[0]=65535;check(av1_cdef_filter(halo,8,8,8,3,7,2,3)==v);
    reject([&]{av1_cdef_direction(a,9);});reject([&]{av1_cdef_filter(halo,8,8,8,8,7,2,3);});
    halo[26]=65535;reject([&]{av1_cdef_filter(halo,8,8,8,0,0,0,3);});
}
void vectors(const char* in,const char* out){
    std::ifstream src(std::filesystem::path(in),std::ios::binary);
    std::ofstream dst(std::filesystem::path(out),std::ios::binary|std::ios::trunc);
    check(bool(src)&&bool(dst));char kind;unsigned d,count=0;
    while(src>>kind){
        check(bool(src>>d)&&(d==8||d==10||d==12));
        if(kind=='D'){
            std::array<std::uint16_t,64> a{};
            for(auto& z:a){unsigned x;check(bool(src>>x)&&x<(1u<<d));z=static_cast<std::uint16_t>(x);}
            const auto v=av1_cdef_direction(a,d);dst<<"D "<<v.direction<<' '<<v.variance<<'\n';
        }else if(kind=='F'){
            unsigned w,h,dir,p,s,dam,edges;check(bool(src>>w>>h>>dir>>p>>s>>dam>>edges));
            check((w==4||w==8)&&(h==4||h==8)&&edges<16);
            std::vector<std::uint16_t> a((w+4)*(h+4));
            for(unsigned y=0;y<h+4;++y)for(unsigned x=0;x<w+4;++x){
                unsigned v;check(bool(src>>v)&&v<(1u<<d));
                const bool missing=(x<2&&!(edges&1))||(x>=w+2&&!(edges&2))||
                                   (y<2&&!(edges&4))||(y>=h+2&&!(edges&8));
                a[y*(w+4)+x]=missing?65535:static_cast<std::uint16_t>(v);
            }
            const auto v=av1_cdef_filter(a,w,h,d,dir,p,s,dam);
            dst<<"F";for(unsigned i=0;i<w*h;++i)dst<<' '<<v[i];dst<<'\n';
        }else check(false);
        ++count;
    }
    check(src.eof()&&count&&bool(dst));
}
}
int main(int argc,char** argv){try{self_test();if(argc==4&&std::string_view(argv[1])=="--external-vectors")vectors(argv[2],argv[3]);else check(argc==1);
    std::cout<<"AV1 CDEF direction and immutable halo filter PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
