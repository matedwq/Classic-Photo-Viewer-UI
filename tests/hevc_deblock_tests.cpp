#include "hevc_deblock.hpp"
#include <iostream>
#include <stdexcept>
int main(){try{
    using namespace cpv;unsigned checks=0;
    for(unsigned depth:{8u,10u}){
        int scale=1<<(depth-8);
        for(unsigned comp=0;comp<3;++comp){
            HevcDeblockPatch v{};
            v.fill(128*scale);
            HevcDeblockConfig c{depth,comp,64,{24,24},{false,false},{false,false}};
            if(hevc_deblock_edge(v,c)!=v)return 1;checks+=64;
            for(unsigned i=0;i<64;++i)v[i]=(i%8<4?100:104)*scale;
            c.tc={0,0};if(hevc_deblock_edge(v,c)!=v)return 1;checks+=64;
            c.tc={24,24};c.protect_p={true,true};c.protect_q={true,true};
            if(hevc_deblock_edge(v,c)!=v)return 1;checks+=64;
            c.protect_p={false,false};c.protect_q={false,false};
            auto result=hevc_deblock_edge(v,c);
            for(unsigned i=0;i<64;++i){
                if(i%8==0||i%8==7||(comp&&(i%8<3||i%8>4))){
                    if(result[i]!=v[i])return 1;
                }else if(result[i]<100*scale||result[i]>104*scale)return 1;
                ++checks;
            }
            if(result==v)return 1;
        }
    }
    HevcDeblockPatch p{};unsigned rejected=0;
    auto bad=[&](HevcDeblockConfig c){try{(void)hevc_deblock_edge(p,c);}catch(const std::runtime_error&){++rejected;}};
    bad({12,0,64,{1,1}});bad({8,3,64,{1,1}});bad({8,0,65,{1,1}});bad({8,0,64,{25,1}});
    p[0]=-1;bad({8,0,64,{1,1}});p[0]=256;bad({8,0,64,{1,1}});
    if(rejected!=6)return 1;
    std::cout<<"HEVC deblock analytic "<<checks<<" samples; 6 invalid rejected PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
