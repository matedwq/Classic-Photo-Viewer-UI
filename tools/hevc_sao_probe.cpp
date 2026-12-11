#include "hevc_sao.hpp"
#include <iostream>
#include <stdexcept>
int main(){try{
    unsigned id,depth;cpv::HevcSaoComponent s;
    while(std::cin>>id){
        if(!(std::cin>>depth>>s.type>>s.band>>s.edge))return 2;
        for(auto& v:s.offsets)if(!(std::cin>>v))return 2;
        if(depth!=8&&depth!=10)return 2;
        std::vector<std::uint16_t> p(100);
        for(auto& v:p){int n;if(!(std::cin>>n)||n<0||n>=(1<<depth))return 2;v=static_cast<std::uint16_t>(n);}
        auto out=cpv::hevc_sao_region(p,10,10,1,1,8,8,depth,s);
        std::cout<<id;for(auto v:out)std::cout<<' '<<v;std::cout<<'\n';
    }
    return std::cin.eof()?0:2;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
