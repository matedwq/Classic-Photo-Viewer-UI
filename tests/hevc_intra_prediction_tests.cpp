#include "hevc_intra_prediction.hpp"
#include <iostream>
#include <stdexcept>
int main(){try{
    using cpv::hevc_intra_predict;
    unsigned checks=0;
    for(unsigned depth:{8u,10u})for(unsigned log=2;log<=5;++log){
        unsigned n=1u<<log;int max=(1<<depth)-1;
        for(unsigned comp=0;comp<3;++comp)for(unsigned mode=0;mode<35;++mode)
            for(int v:{0,max/2,max}){
                std::vector<int> edge(2*n,v);
                auto p=hevc_intra_predict(log,depth,comp,mode,v,edge,edge);
                if(p.size()!=n*n)return 1;
                for(int x:p){if(x!=v)return 1;++checks;}
            }
        std::vector<int> t(2*n),l(2*n);
        for(unsigned i=0;i<2*n;++i){t[i]=int(i);l[i]=int(2*n-i);}
        auto v=hevc_intra_predict(log,depth,1,26,0,t,l);
        auto h=hevc_intra_predict(log,depth,2,10,0,t,l);
        for(unsigned y=0;y<n;++y)for(unsigned x=0;x<n;++x){
            if(v[y*n+x]!=t[x]||h[y*n+x]!=l[y])return 1;
            checks+=2;
        }
    }
    unsigned rejected=0;
    std::vector<int> edge(8,0);
    auto bad=[&](unsigned l,unsigned d,unsigned c,unsigned m,int corner,std::span<const int> t){
        try{(void)hevc_intra_predict(l,d,c,m,corner,t,edge);}
        catch(const std::runtime_error&){++rejected;}
    };
    bad(1,8,0,0,0,edge);bad(6,8,0,0,0,edge);bad(2,12,0,0,0,edge);
    bad(2,8,3,0,0,edge);bad(2,8,0,35,0,edge);bad(2,8,0,0,-1,edge);
    bad(2,8,0,0,256,edge);bad(2,8,0,0,0,{});
    edge[7]=256;bad(2,8,0,0,0,edge);
    if(rejected!=9)return 1;
    std::cout<<"HEVC intra prediction analytic "<<checks<<" samples; "<<rejected<<" invalid rejected PASS\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
