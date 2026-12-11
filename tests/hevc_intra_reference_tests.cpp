#include "hevc_intra_references.hpp"
#include <algorithm>
#include <iostream>
#include <stdexcept>
int main(){try{
    using namespace cpv;
    unsigned checks=0;
    for(unsigned depth:{8u,10u})for(unsigned log=2;log<=5;++log){
        unsigned n=1u<<log,edge=2*n;
        std::vector<int> t(edge,-1),l(edge,-1);
        auto check=[&](const HevcIntraReferences& a,int want){
            if(a.corner!=want||a.top.size()!=edge||a.left.size()!=edge||
               !std::all_of(a.top.begin(),a.top.end(),[&](int v){return v==want;})||
               !std::all_of(a.left.begin(),a.left.end(),[&](int v){return v==want;}))
                throw std::runtime_error("reference substitution");
            checks+=2*edge+1;
        };
        check(hevc_prepare_intra_references(log,depth,0,0,true,false,-1,t,l),1<<(depth-1));
        for(unsigned pos=0;pos<2*edge+1;++pos){
            int c=-1;
            if(pos<edge)l[pos]=17;else if(pos==edge)c=17;else t[pos-edge-1]=17;
            check(hevc_prepare_intra_references(log,depth,0,0,true,false,c,t,l),17);
            std::fill(t.begin(),t.end(),-1);std::fill(l.begin(),l.end(),-1);
        }
    }
    std::vector<int> t(64,100),l(64,100);
    t[0]=108;l[0]=104;
    auto weak=hevc_prepare_intra_references(5,8,0,0,false,false,100,t,l);
    if(weak.filter!=HevcReferenceFilter::weak||weak.corner!=103||weak.top[0]!=104||weak.left[0]!=102)return 1;
    auto strong=hevc_prepare_intra_references(5,8,0,0,true,false,100,t,l);
    if(strong.filter!=HevcReferenceFilter::strong||strong.corner!=100||strong.top[0]!=100||strong.left[0]!=100)return 1;
    auto none=hevc_prepare_intra_references(5,8,1,0,true,false,100,t,l);
    if(none.filter!=HevcReferenceFilter::none||none.top!=t||none.left!=l)return 1;
    unsigned rejected=0;
    auto bad=[&](unsigned log,unsigned depth,unsigned comp,unsigned mode,int corner,std::span<const int> top){
        try{(void)hevc_prepare_intra_references(log,depth,comp,mode,true,false,corner,top,l);}
        catch(const std::runtime_error&){++rejected;}
    };
    bad(1,8,0,0,0,t);bad(6,8,0,0,0,t);bad(5,12,0,0,0,t);
    bad(5,8,3,0,0,t);bad(5,8,0,35,0,t);bad(5,8,0,0,-2,t);
    bad(5,8,0,0,256,t);bad(5,8,0,0,0,{});t[0]=256;bad(5,8,0,0,0,t);
    if(rejected!=9)return 1;
    std::cout<<"HEVC intra reference analytic "<<checks<<" substitution samples; 3 filter cases; 9 invalid rejected PASS\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
