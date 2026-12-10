#include "hevc_inverse_transform.hpp"
#include <iostream>
#include <stdexcept>
int main(){try{
    using namespace cpv;unsigned checks=0;
    for(unsigned depth:{8u,10u})for(unsigned log=2;log<=5;++log){
        unsigned n=1u<<log;
        for(int dc:{-32768,-128,-1,0,1,128,32767}){
            std::vector<int> in(n*n);in[0]=dc;
            auto v=hevc_inverse_transform(in,log,depth,false);
            auto floor=[](int x,int d){return x>=0?x/d:-((-x+d-1)/d);};
            int q=floor(dc+1,2),d=1<<(20-depth);
            int expect=floor(64*q+d/2,d);
            for(int x:v){if(x!=expect)return 1;++checks;}
        }
        std::vector<int> in(n*n);in[0]=128;
        if(log==2){
            auto dst=hevc_inverse_transform(in,log,depth,true);
            const int v[]={29,55,74,84};int shift=20-depth;
            for(unsigned y=0;y<4;++y)for(unsigned x=0;x<4;++x){
                if(dst[y*4+x]!=((v[y]*v[x]+(1<<(shift-1)))>>shift))return 1;
                ++checks;
            }
        }
    }
    unsigned rejected=0;
    auto bad=[&](std::vector<int> a,unsigned l,unsigned d,bool dst){
        try{(void)hevc_inverse_transform(a,l,d,dst);}catch(const std::runtime_error&){++rejected;}
    };
    bad({},2,8,false);bad(std::vector<int>(16),1,8,false);bad(std::vector<int>(16),2,12,false);
    bad(std::vector<int>(64),3,8,true);bad(std::vector<int>(16,32768),2,8,false);
    if(rejected!=5)return 1;
    std::cout<<"HEVC inverse transform analytic "<<checks<<" exact samples; "<<rejected<<" invalid rejected PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
