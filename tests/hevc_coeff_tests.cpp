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
    std::cout<<"HEVC grouped coefficient scan "<<total<<" permutation entries PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
