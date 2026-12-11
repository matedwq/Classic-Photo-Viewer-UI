#include "hevc_deblock.hpp"
#include <algorithm>
#include <cstdlib>
#include <stdexcept>
namespace cpv {
namespace {
int shift_floor(int v,int s){
    const int d=1<<s;
    return v>=0?v/d:-((-v+d-1)/d);
}
struct EdgeLine {
    std::array<int,4> p,q; // nearest first
    explicit EdgeLine(const int* s):p{s[3],s[2],s[1],s[0]},q{s[4],s[5],s[6],s[7]}{}
    int curvature(bool right) const {
        const auto& v=right?q:p;
        return std::abs(v[0]+v[2]-2*v[1]);
    }
    bool smooth(int beta,int tc) const {
        return 2*(curvature(false)+curvature(true))<beta/4 &&
            std::abs(p[3]-p[0])+std::abs(q[3]-q[0])<beta/8 &&
            std::abs(p[0]-q[0])<(5*tc+1)/2;
    }
};
// Normative strong filter expressed symmetrically as three weighted means.
std::array<int,3> strong_side(const std::array<int,4>& s,const std::array<int,4>& other,int tc){
    std::array<int,3> means{
        (2*(s[0]+s[1]+other[0])+s[2]+other[1]+4)/8,
        (s[0]+s[1]+s[2]+other[0]+2)/4,
        (s[0]+s[1]+3*s[2]+2*s[3]+other[0]+4)/8
    };
    for(unsigned i=0;i<3;++i)means[i]=std::clamp(means[i],s[i]-2*tc,s[i]+2*tc);
    return means;
}
}
HevcDeblockPatch hevc_deblock_edge(const HevcDeblockPatch& in,const HevcDeblockConfig& cfg){
    if((cfg.bit_depth!=8&&cfg.bit_depth!=10)||cfg.component>2||cfg.beta>64||
       cfg.tc[0]>24||cfg.tc[1]>24)throw std::runtime_error("HEVC deblock thresholds");
    int max=(1<<cfg.bit_depth)-1,scale=1<<(cfg.bit_depth-8);
    if(std::any_of(in.begin(),in.end(),[&](int v){return v<0||v>max;}))
        throw std::runtime_error("HEVC deblock sample range");
    HevcDeblockPatch out=in;
    const int beta=int(cfg.beta)*scale;
    for(unsigned g=0;g<2;++g){
        int tc=int(cfg.tc[g])*scale;
        if(!tc||(cfg.protect_p[g]&&cfg.protect_q[g]))continue;
        EdgeLine first(in.data()+32*g),last(in.data()+32*g+24);
        int dp=first.curvature(false)+last.curvature(false);
        int dq=first.curvature(true)+last.curvature(true);
        if(!cfg.component&&dp+dq>=beta)continue;
        bool strong=!cfg.component&&first.smooth(beta,tc)&&last.smooth(beta,tc);
        int second_limit=(beta+beta/2)/8;
        for(unsigned row=4*g;row<4*g+4;++row){
            EdgeLine l(in.data()+8*row);
            auto* dst=out.data()+8*row;
            auto write=[&](bool right,unsigned k,int v){
                if(!(right?cfg.protect_q[g]:cfg.protect_p[g]))
                    dst[right?4+k:3-k]=std::clamp(v,0,max);
            };
            if(strong){
                auto p=strong_side(l.p,l.q,tc),q=strong_side(l.q,l.p,tc);
                for(unsigned k=0;k<3;++k){write(false,k,p[k]);write(true,k,q[k]);}
                continue;
            }
            int gap=l.q[0]-l.p[0],far=l.q[1]-l.p[1];
            int delta=cfg.component?shift_floor(4*gap-far+4,3):shift_floor(9*gap-3*far+8,4);
            if(!cfg.component&&std::abs(delta)>=10*tc)continue;
            delta=std::clamp(delta,-tc,tc);
            write(false,0,l.p[0]+delta);write(true,0,l.q[0]-delta);
            if(cfg.component)continue;
            for(unsigned side=0;side<2;++side){
                if((side?dq:dp)>=second_limit)continue;
                const auto& v=side?l.q:l.p;
                int correction=shift_floor((v[0]+v[2]+1)/2-v[1]+(side?-delta:delta),1);
                write(side!=0,1,v[1]+std::clamp(correction,-tc/2,tc/2));
            }
        }
    }
    return out;
}
} // namespace cpv
