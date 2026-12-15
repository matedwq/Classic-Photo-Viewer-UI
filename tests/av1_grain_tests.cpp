#include "av1_grain.hpp"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
namespace {
void check(bool b){if(!b)throw std::runtime_error("AV1 grain primitive mismatch");}
template<class F>void reject(F f){try{f();}catch(const std::runtime_error&){return;}throw std::runtime_error("AV1 grain accepted invalid input");}
}
int main(int argc,char**argv){try{
    if(argc==4&&std::string(argv[1])=="--external-vectors"){
        std::ifstream in{std::filesystem::path(argv[2])};
        std::ofstream out{std::filesystem::path(argv[3]),std::ios::binary};check(bool(in)&&bool(out));
        char mode;unsigned count=0;
        while(in>>mode){
            if(mode=='R'){
                unsigned seed,bits,n;check(bool(in>>seed>>bits>>n)&&seed<=65535&&n&&n<=65536);
                std::uint16_t state=static_cast<std::uint16_t>(seed);
                out<<"R";for(unsigned i=0;i<n;++i)out<<' '<<cpv::av1_grain_random(state,bits);
                out<<' '<<state<<'\n';
            }else if(mode=='S'){
                unsigned d,n;check(bool(in>>d>>n)&&n<=14);
                std::vector<unsigned> x(n),y(n);for(unsigned i=0;i<n;++i)check(bool(in>>x[i]>>y[i]));
                auto a=cpv::av1_grain_scaling(d,x,y);out<<"S";for(auto v:a)out<<' '<<unsigned(v);out<<'\n';
            }else if(mode=='G'){
                unsigned d,seed,shift,lag,cs,p,sx,sy,yl;
                check(bool(in>>d>>seed>>shift>>lag>>cs>>p>>sx>>sy>>yl)&&lag<=3&&yl<=1);
                const unsigned n=2*lag*(lag+1);
                std::vector<int> y(n),c(n+yl);
                for(auto& v:y)check(bool(in>>v));
                for(auto& v:c)check(bool(in>>v));
                cpv::Av1GrainTemplate l;
                if(p&&yl)l=cpv::av1_grain_template(d,seed,shift,lag,cs,0,0,0,y);
                auto a=cpv::av1_grain_template(d,seed,shift,lag,cs,p,sx,sy,p?std::span<const int>(c):std::span<const int>(y),p&&yl?&l:nullptr);
                out<<"G";for(auto v:a.samples)out<<' '<<v;out<<'\n';
            }else check(false);
            ++count;
        }
        check(in.eof()&&count&&bool(out));return 0;
    }
    check(argc==1);
    std::uint16_t state=1;check(cpv::av1_grain_random(state,16)==32768&&state==32768);
    state=0;check(cpv::av1_grain_random(state,11)==0);
    reject([&]{cpv::av1_grain_random(state,0);});reject([&]{cpv::av1_grain_random(state,17);});
    const std::vector<unsigned> x{0,255},y{255,0};
    auto a=cpv::av1_grain_scaling(8,x,y);check(a.size()==256&&a.front()==255&&a.back()==0&&a[128]==127);
    for(unsigned d:{8u,10u,12u}){
        auto z=cpv::av1_grain_scaling(d,{},{});check(z.size()==(1u<<d)&&std::all_of(z.begin(),z.end(),[](auto v){return !v;}));
        auto g=cpv::av1_grain_template(d,0,0,0,6,0,0,0,{});
        const unsigned shift=12-d;const int fixed=shift?int((56+(1u<<(shift-1)))>>shift):56;
        check(g.width==82&&g.height==73&&g.samples.size()==5986&&std::all_of(g.samples.begin(),g.samples.end(),[&](auto v){return v==fixed;}));
        auto h=cpv::av1_grain_template(d,1234,0,0,6,0,0,0,{});
        check(g.samples!=h.samples);
        const std::vector<int> c{32};
        auto uv=cpv::av1_grain_template(d,1234,0,0,6,1,1,1,c,&h);
        check(uv.width==44&&uv.height==38&&uv.samples.size()==1672);
    }
    reject([&]{cpv::av1_grain_scaling(9,x,y);});
    reject([&]{cpv::av1_grain_template(8,1,4,0,6,0,0,0,{});});
    reject([&]{cpv::av1_grain_template(8,1,0,4,6,0,0,0,{});});
    std::cout<<"AV1 grain random, scaling and template primitives PASS\n";return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}
