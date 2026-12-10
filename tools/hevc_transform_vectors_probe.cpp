#include "hevc_inverse_transform.hpp"
#include <iostream>
#include <stdexcept>
int main(){try{
    std::ios::sync_with_stdio(false);std::cin.tie(nullptr);
    unsigned id,depth,log,dst;
    while(std::cin>>id){
        if(!(std::cin>>depth>>log>>dst)||log<2||log>5||dst>1)
            throw std::runtime_error("transform vector header");
        std::vector<int> in(1u<<(2*log));
        for(auto& v:in)if(!(std::cin>>v))throw std::runtime_error("truncated vector");
        auto out=cpv::hevc_inverse_transform(in,log,depth,dst!=0);
        std::cout<<id;
        for(int v:out)std::cout<<' '<<v;
        std::cout<<'\n';
    }
    if(!std::cin.eof())throw std::runtime_error("invalid vector stream");
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
