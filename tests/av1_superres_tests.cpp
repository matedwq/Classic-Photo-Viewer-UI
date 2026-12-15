#include "av1_superres.hpp"
#include <algorithm>
#include <fstream>
#include <filesystem>
#include <iostream>
#include <stdexcept>
namespace {
void check(bool v){if(!v)throw std::runtime_error("AV1 superres mismatch");}
template<class F>void reject(F f){try{f();}catch(const std::runtime_error&){return;}throw std::runtime_error("AV1 superres accepted invalid input");}
}
int main(int argc,char** argv){try{
    if(argc==4&&(std::string(argv[1])=="--external-vectors"||std::string(argv[1])=="--padded-vectors")){
        const bool padded=std::string(argv[1])=="--padded-vectors";
        std::ifstream in{std::filesystem::path(argv[2])};
        std::ofstream out{std::filesystem::path(argv[3]),std::ios::binary};
        check(bool(in)&&bool(out));unsigned d,n,w,count=0;
        while(in>>d>>n>>w){
            check(n>=1&&n<=65536&&w>=n&&w<=65536);
            unsigned extent=n;
            if(padded)check(bool(in>>extent)&&extent>=n&&extent-n<=7&&extent<=65536);
            else check(w>n);
            std::vector<std::uint16_t> src(extent);
            for(auto& v:src){unsigned x;check(bool(in>>x)&&x<=65535);v=static_cast<std::uint16_t>(x);}
            const auto dst=padded?cpv::av1_superres_padded_row(src,n,w,d):cpv::av1_superres_row(src,w,d);
            out<<"U";for(auto v:dst)out<<' '<<v;out<<'\n';++count;
        }
        check(in.eof()&&count&&bool(out));return 0;
    }
    check(argc==1);
    for(unsigned d:{8u,10u,12u})for(unsigned n:{1u,7u,16u,65u,127u}){
        std::vector<std::uint16_t> src(n,static_cast<std::uint16_t>((1u<<d)-1));
        auto dst=cpv::av1_superres_row(src,n*2,d);
        check(dst.size()==n*2&&std::all_of(dst.begin(),dst.end(),[&](auto v){return v==src[0];}));
        std::fill(src.begin(),src.end(),0);
        dst=cpv::av1_superres_row(src,n*2,d);
        check(std::all_of(dst.begin(),dst.end(),[](auto v){return v==0;}));
    }
    // Exercise all 64 filter phases with a nonzero constant; the
    // output of a normalized kernel must exactly preserve that constant.
    // Derive coverage separately from the row implementation.
    bool phases[64]={};
    for(unsigned w:{31u,63u,65u,127u,129u,257u,513u}){
        const int n=int((w*8+7)/15);
        const auto dx=(std::int64_t(n)*16384+w/2)/w;
        const auto error=std::int64_t(w)*dx-std::int64_t(n)*16384;
        const auto initial=(-(std::int64_t(w)-n)*8192+w/2)/w+128-error/2;
        for(unsigned x=0;x<w;++x)phases[(static_cast<unsigned>(initial+x*dx)&16383u)>>8]=true;
        for(unsigned d:{8u,10u,12u}){
            const auto level=static_cast<std::uint16_t>((1u<<d)-17);
            const std::vector<std::uint16_t> src(static_cast<std::size_t>(n),level);
            const auto dst=cpv::av1_superres_row(src,w,d);
            check(dst.size()==w&&std::all_of(dst.begin(),dst.end(),[&](auto z){return z==level;}));
        }
    }
    check(std::all_of(phases,phases+64,[](bool v){return v;}));
    std::vector<std::uint16_t> v{0,255,0,255};
    const auto copy=v;check(cpv::av1_superres_row(v,7,8).size()==7&&v==copy);
    reject([&]{cpv::av1_superres_row(v,4,8);});
    reject([&]{cpv::av1_superres_row(v,7,9);});
    reject([&]{cpv::av1_superres_row({},7,8);});
    v[0]=256;reject([&]{cpv::av1_superres_row(v,7,8);});
    const std::vector<std::uint16_t> edge{90,90,90,90,90,220,220,220};
    const auto with_padding=cpv::av1_superres_padded_row(edge,5,9,8);
    const auto without_padding=cpv::av1_superres_row(std::span<const std::uint16_t>(edge).first(5),9,8);
    check(with_padding!=without_padding&&with_padding.front()==without_padding.front());
    reject([&]{cpv::av1_superres_padded_row(edge,9,12,8);});
    reject([&]{cpv::av1_superres_padded_row(edge,5,4,8);});
    reject([&]{cpv::av1_superres_padded_row(v,3,7,8);});
    std::cout<<"AV1 superres row geometry, fixed points and bounds PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
