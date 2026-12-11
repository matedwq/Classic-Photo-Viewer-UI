#include "hevc_intra_references.hpp"
#include <iostream>
#include <stdexcept>
int main(){try{
    std::ios::sync_with_stdio(false);std::cin.tie(nullptr);
    unsigned id,depth,log,comp,mode,strong,disabled;
    while(std::cin>>id){
        if(!(std::cin>>depth>>log>>comp>>mode>>strong>>disabled)||log<2||log>5||strong>1||disabled>1)
            throw std::runtime_error("reference vector header");
        unsigned edge=2u<<log;
        std::vector<int> left(edge),top(edge);
        int corner;
        for(unsigned i=edge;i>0;--i)if(!(std::cin>>left[i-1]))throw std::runtime_error("left edge");
        if(!(std::cin>>corner))throw std::runtime_error("corner");
        for(int& v:top)if(!(std::cin>>v))throw std::runtime_error("top edge");
        auto p=cpv::hevc_prepare_intra_references(log,depth,comp,mode,strong!=0,disabled!=0,corner,top,left);
        std::cout<<id<<' '<<unsigned(p.filter);
        for(auto i=p.left.rbegin();i!=p.left.rend();++i)std::cout<<' '<<*i;
        std::cout<<' '<<p.corner;
        for(int v:p.top)std::cout<<' '<<v;
        std::cout<<'\n';
    }
    if(!std::cin.eof())throw std::runtime_error("reference stream");
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
