#include "hevc_coeff.hpp"
#include <iostream>
#include <stdexcept>
int main(){try{
    using namespace cpv;unsigned total=0;
    for(unsigned log=2;log<=5;++log)for(unsigned s=0;s<(log<=3?3u:1u);++s){
        auto order=hevc_coefficient_scan(log,static_cast<HevcScan>(s));unsigned n=1u<<log;
        if(order.size()!=n*n)return 1;
        std::vector<bool> seen(n*n);
        for(unsigned i=0;i<order.size();++i){
            auto p=order[i],g=order[i/16*16];
            if(p.x>=n||p.y>=n||seen[p.y*n+p.x]||p.x/4!=g.x/4||p.y/4!=g.y/4)return 1;
            seen[p.y*n+p.x]=true;++total;
        }
    }
    auto d=hevc_coefficient_scan(2,HevcScan::diagonal);
    if(d[1]!=HevcCoeffPos{0,1}||d[2]!=HevcCoeffPos{1,0}||total!=1520)return 1;
    if(hevc_last_context_index(5,0,8)!=14||hevc_last_context_index(4,1,6)!=16||
       hevc_intra_scan(3,6)!=HevcScan::vertical||hevc_intra_scan(3,30)!=HevcScan::horizontal||
       hevc_intra_scan(4,10)!=HevcScan::diagonal)return 1;
    unsigned scan_cases=0;
    for(unsigned c=0;c<3;++c)for(unsigned log=2;log<=(c?4u:5u);++log)
        for(unsigned m=0;m<35;++m){
            auto want=HevcScan::diagonal;
            if(log==2||(!c&&log==3)){
                if(m>=6&&m<=14)want=HevcScan::vertical;
                if(m>=22&&m<=30)want=HevcScan::horizontal;
            }
            if(hevc_intra_scan_420(log,m,c)!=want)return 1;
            ++scan_cases;
        }
    try{(void)hevc_intra_scan_420(5,0,1);return 1;}catch(const std::runtime_error&){}
    try{(void)hevc_intra_scan_420(3,0,3);return 1;}catch(const std::runtime_error&){}
    std::cout<<"HEVC 420 component scan "<<scan_cases<<" exact checks PASS\n";
    std::cout<<"HEVC grouped coefficient scan "<<total<<" permutation entries PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
