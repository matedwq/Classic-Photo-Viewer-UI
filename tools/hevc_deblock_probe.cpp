#include "hevc_deblock.hpp"
#include <iostream>
#include <stdexcept>
int main(){try{
    std::ios::sync_with_stdio(false);std::cin.tie(nullptr);
    unsigned id,depth,comp,orientation,beta,t0,t1,pp0,pp1,pq0,pq1;
    while(std::cin>>id){
        if(!(std::cin>>depth>>comp>>orientation>>beta>>t0>>t1>>pp0>>pp1>>pq0>>pq1)||
           orientation>1||pp0>1||pp1>1||pq0>1||pq1>1)throw std::runtime_error("deblock header");
        cpv::HevcDeblockPatch v;
        for(auto& x:v)if(!(std::cin>>x))throw std::runtime_error("deblock input");
        auto out=cpv::hevc_deblock_edge(v,{depth,comp,beta,{t0,t1},{bool(pp0),bool(pp1)},{bool(pq0),bool(pq1)}});
        std::cout<<id;for(int x:out)std::cout<<' '<<x;std::cout<<'\n';
    }
    if(!std::cin.eof())throw std::runtime_error("deblock stream");
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
