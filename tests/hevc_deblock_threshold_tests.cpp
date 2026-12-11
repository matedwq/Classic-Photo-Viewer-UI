#include "hevc_deblock.hpp"
#include <iostream>
#include <stdexcept>
int main(){try{
    using namespace cpv;unsigned edges=0,rejected=0;
    for(unsigned w:{8u,16u,32u,64u})for(unsigned h:{8u,16u,32u,64u})
    for(bool v:{false,true})for(unsigned n=0;n<=(v?w:h);n+=4)
    for(unsigned a=0;a<(v?h:w);a+=4)for(bool e:{false,true})for(bool d:{false,true}){
        auto expected=e&&!d&&n!=0&&n!=(v?w:h)&&n%8==0?2u:0u;
        if(hevc_intra_edge_strength(w,h,v?n:a,v?a:n,v,e,d)!=expected)return 1;
        ++edges;
    }
    auto eq=[](unsigned depth,unsigned c,int p,int q,unsigned s,int b,int t,int o,unsigned beta,unsigned tc){
        auto r=hevc_deblock_thresholds(depth,c,p,q,s,b,t,o);return r.beta==beta&&r.tc==tc;
    };
    if(!eq(8,0,51,51,2,6,6,0,64,24)||!eq(8,0,16,16,2,0,0,0,6,1)||
       !eq(10,0,-12,-11,2,0,0,0,0,0)||!eq(8,0,51,51,0,6,6,0,0,0)||
       !eq(8,1,51,51,1,0,0,0,0,0)||!eq(8,1,51,51,2,0,0,12,0,24)||
       !eq(8,0,28,29,2,0,0,0,20,3)||!eq(8,0,17,17,1,0,0,0,7,0))return 1;
    auto bad=[&](auto f){try{f();}catch(const std::runtime_error&){++rejected;}};
    bad([]{hevc_deblock_thresholds(12,0,0,0,2,0,0);});
    bad([]{hevc_deblock_thresholds(8,3,0,0,2,0,0);});
    bad([]{hevc_deblock_thresholds(8,0,-1,0,2,0,0);});
    bad([]{hevc_deblock_thresholds(10,0,0,52,2,0,0);});
    bad([]{hevc_deblock_thresholds(8,0,0,0,3,0,0);});
    bad([]{hevc_deblock_thresholds(8,0,0,0,2,7,0);});
    bad([]{hevc_deblock_thresholds(8,0,0,0,2,0,-7);});
    bad([]{hevc_deblock_thresholds(8,1,0,0,2,0,0,13);});
    bad([]{hevc_deblock_thresholds(8,0,0,0,2,0,0,1);});
    bad([]{hevc_intra_edge_strength(7,8,0,0,true,true,false);});
    bad([]{hevc_intra_edge_strength(8,8,0,8,true,true,false);});
    bad([]{hevc_intra_edge_strength(8,8,3,0,true,true,false);});
    if(rejected!=12)return 1;
    std::cout<<"HEVC deblock geometry "<<edges<<" cases; 8 threshold anchors; "<<rejected<<" invalid rejected PASS\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
