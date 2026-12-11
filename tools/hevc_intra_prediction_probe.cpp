#include "hevc_intra_prediction.hpp"
#include <iostream>
#include <stdexcept>
int main(){try{
    std::ios::sync_with_stdio(false);std::cin.tie(nullptr);
    unsigned id,depth,log,comp,mode;int corner;
    while(std::cin>>id){
        if(!(std::cin>>depth>>log>>comp>>mode>>corner)||log<2||log>5)
            throw std::runtime_error("prediction vector header");
        std::vector<int> top(2u<<log),left(2u<<log);
        for(auto* edge:{&top,&left})for(int& v:*edge)
            if(!(std::cin>>v))throw std::runtime_error("truncated edge");
        auto p=cpv::hevc_intra_predict(log,depth,comp,mode,corner,top,left);
        std::cout<<id;for(int v:p)std::cout<<' '<<v;std::cout<<'\n';
    }
    if(!std::cin.eof())throw std::runtime_error("invalid vector stream");
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
