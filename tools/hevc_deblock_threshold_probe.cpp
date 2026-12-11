#include "hevc_deblock.hpp"
#include <iostream>
#include <exception>
int main(){try{
    unsigned depth,comp,bs;int p,q,b,t,o;
    while(std::cin>>depth>>comp>>p>>q>>bs>>b>>t>>o){
        auto r=cpv::hevc_deblock_thresholds(depth,comp,p,q,bs,b,t,o);
        std::cout<<r.beta<<' '<<r.tc<<'\n';
    }
    return std::cin.eof()?0:1;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
