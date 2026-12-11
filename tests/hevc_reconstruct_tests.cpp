#include "hevc_reconstruct.hpp"
#include <iostream>
#include <stdexcept>
int main(){try{
    using cpv::hevc_add_residual;
    unsigned checks=0;
    for(unsigned depth:{8u,10u}){
        int max=(1<<depth)-1;
        for(int p=0;p<=max;++p){
            std::vector<int> pred(9,p),delta{-32768,-1024,-255,-1,0,1,255,1024,32767};
            auto pixels=hevc_add_residual(pred,delta,depth);
            for(unsigned i=0;i<delta.size();++i){
                int want=p+delta[i];if(want<0)want=0;if(want>max)want=max;
                if(pixels[i]!=want)return 1;++checks;
            }
            if(hevc_add_residual(pred,{},depth)!=pred)return 1;checks+=9;
        }
    }
    unsigned rejected=0;
    auto bad=[&](std::vector<int> p,std::vector<int> r,unsigned depth){
        try{(void)hevc_add_residual(p,r,depth);}catch(const std::runtime_error&){++rejected;}
    };
    bad({}, {},8);bad({0},{0,1},8);bad({0},{0},12);bad({256},{0},8);
    bad({-1},{0},8);bad({0},{32768},10);bad({0},{-32769},10);
    bad(std::vector<int>(1025),{},8);
    if(rejected!=8)return 1;
    std::cout<<"HEVC reconstruction clip/add "<<checks<<" exact samples; 8 invalid rejected PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
