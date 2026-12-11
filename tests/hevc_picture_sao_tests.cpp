#include "hevc_picture_sao.hpp"
#include <iostream>
#include <stdexcept>
int main(){try{
    using namespace cpv;unsigned cases=0,bad=0;
    for(unsigned depth:{8u,10u})for(unsigned chroma:{0u,1u}){
        HevcReconstruction src;src.bit_depth=depth;src.chroma=chroma;
        for(unsigned c=0;c<(chroma?3u:1u);++c){
            auto& p=src.planes[c];p.width=24/(c?2:1);p.height=16/(c?2:1);
            for(unsigned y=0;y<p.height;++y)for(unsigned x=0;x<p.width;++x)
                p.samples.push_back(static_cast<std::uint16_t>((64+(x%3)*3+(y%4)*2)<<(depth-8)));
        }
        // 3x2 CTUs, a left merge and an up merge; all classes appear.
        std::vector<HevcFirstCtu> ctus(6);
        for(unsigned c=0;c<(chroma?3u:1u);++c){
            ctus[0].sao[c]={1,8,0,{3,-2,1,-1}};
            ctus[1].sao[c]=ctus[0].sao[c];
            ctus[2].sao[c]={2,0,2,{4,2,-2,-4}};
            ctus[3].sao[c]=ctus[0].sao[c];
            ctus[4].sao[c]={2,0,0,{4,2,-2,-4}};
        }
        ctus[1].merge_left=true;ctus[3].merge_up=true;
        auto actual=src,expected=src;
        for(unsigned c=0;c<(chroma?3u:1u);++c){
            const auto& p=src.planes[c];auto& dst=expected.planes[c];unsigned step=8/(c?2:1);
            for(unsigned k=0;k<6;++k){
                unsigned x=k%3*step,y=k/3*step;
                auto block=hevc_sao_region(p.samples,p.width,p.height,x,y,step,step,depth,ctus[k].sao[c]);
                for(unsigned j=0;j<step;++j)for(unsigned i=0;i<step;++i)
                    dst.samples[(y+j)*p.width+x+i]=block[j*step+i];
            }
        }
        auto stats=hevc_sao_picture(actual,3,true,bool(chroma),ctus);
        if(stats.merge_left!=1||stats.merge_up!=1)return 1;
        for(unsigned c=0;c<(chroma?3u:1u);++c){
            if(actual.planes[c].samples!=expected.planes[c].samples||
               stats.band_ctus[c]!=3||stats.edge_ctus[c]!=2||
               !stats.band_changed[c]||!stats.edge_changed[c])return 1;
        }
        auto off=src;auto identity=hevc_sao_picture(off,3,false,false,std::vector<HevcFirstCtu>(6));
        for(unsigned c=0;c<3;++c)if(off.planes[c].samples!=src.planes[c].samples||
            identity.band_changed[c]||identity.edge_changed[c])return 1;
        auto reject=[&](auto v,bool l,bool ch,unsigned log=3){
            auto im=src;try{hevc_sao_picture(im,log,l,ch,v);}catch(const std::runtime_error&){++bad;return;}
            throw std::runtime_error("invalid SAO accepted");
        };
        auto v=ctus;v.pop_back();reject(v,true,bool(chroma));
        v=ctus;v[0].merge_left=true;reject(v,true,bool(chroma));
        v=ctus;v[1].sao[0].offsets[0]=1;reject(v,true,bool(chroma));
        v=ctus;v[0].merge_up=true;reject(v,true,bool(chroma));
        v=ctus;v[3].merge_left=true;reject(v,true,bool(chroma));
        reject(ctus,false,bool(chroma));reject(ctus,true,bool(chroma),7);
        ++cases;
    }
    std::cout<<"HEVC picture SAO "<<cases<<" format/merge/halo cases; "<<bad<<" invalid rejected PASS\n";
    return cases==4&&bad==28?0:1;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
