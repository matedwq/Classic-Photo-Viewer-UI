#include "benchmark_encode.hpp"
#include "hevc_cabac_tables.hpp"
#include "hevc_levels.hpp"
#include <cstdlib>

namespace cpv::bench::encode {
namespace {
// Single I slice with 16x16 prediction and one DC coefficient per plane.
// Share the normative CABAC tables and context initialization with the reader.
struct Cabac:Interval {
    static constexpr int qp=22;
    HevcIntraContexts cu=init_hevc_intra_contexts(qp);
    HevcTransformContexts tu=init_hevc_transform_contexts(qp);
    HevcLastContexts last=init_hevc_last_contexts(qp);
    HevcLevelContexts levels=init_hevc_level_contexts(qp);
    Cabac():Interval(9,510){}
    void bin(HevcCabacContext& c,bool bit){
        unsigned n=hevc_tables::lps[c.state][(width>>6)&3];
        if(bit==c.mps){
            select(0,width-n);
            if(c.state<62)++c.state;
        }else{
            select(width-n,n);
            if(!c.state)c.mps=!c.mps;
            c.state=hevc_tables::next_lps[c.state];
        }
    }
    void bypass(bool bit){auto n=width;shift();if(bit)offset(n);width=n;}
    void coeff(unsigned component,int value){
        auto ctx=hevc_last_context_index(component?3:4,component,0);
        bin(last.x[ctx],false);bin(last.y[ctx],false);
        auto n=unsigned(std::abs(value));
        bin(levels.greater1[component?17:1],n>1);
        if(n>1)bin(levels.greater2[component?4:0],n>2);
        bypass(value<0);
        if(n<3)return;
        n-=3;
        auto suffix=n>=3?std::bit_width(n-2)-1:0;
        for(unsigned i=0;i<std::min(3u,n)+suffix;++i)bypass(true);
        bypass(false);
        while(suffix)bypass(((n-2)>>--suffix)&1);
    }
    void block(std::array<int,3> delta,bool end){
        bin(cu.split[0],false);
        bin(cu.prev_intra_luma,true);bypass(true);bypass(false); // MPM #1, DC
        bin(cu.intra_chroma,false);
        bin(tu.chroma[0],delta[1]!=0);bin(tu.chroma[0],delta[2]!=0);
        bin(tu.luma[1],delta[0]!=0);
        for(unsigned i=0;i<3;++i)if(delta[i])coeff(i,delta[i]);
        if(end){offset(width-2);width=2;}else select(0,width-2);
    }
};
Bytes nal(unsigned type,View bytes){
    Bytes out{std::uint8_t(type<<1),1};
    unsigned zero=0;
    for(auto n:bytes){
        if(zero>=2&&n<=3){out.push_back(3);zero=0;}
        out.push_back(n);zero=n?0:zero+1;
    }
    return out;
}
}
void encode_hevc(const Source& s,bool ten,Bytes& config,Bytes& data){
    int height=(s.h+15)&~15;
    int profile=ten?2:1;
    Bytes ptl;le(ptl,profile,1);be(ptl,1u<<(31-profile));
    ptl.insert(ptl.end(),{0xb0,0,0,0,0,0,186});
    Bits vps,sps,pps;
    vps.msb(0x0c01ffff,32);append(vps.b,ptl);
    vps.msb(7,4);vps.msb(0,6);vps.ue(0);vps.msb(0,2);vps.trail();
    sps.msb(1,8);append(sps.b,ptl);
    sps.ue(0);sps.ue(1);sps.ue(s.w);sps.ue(height);sps.msb(height!=s.h);
    if(height!=s.h){sps.ue(0);sps.ue(0);sps.ue(0);sps.ue((height-s.h)/2);}
    sps.ue(ten?2:0);sps.ue(ten?2:0);sps.ue(4);
    sps.msb(7,4);
    for(unsigned n:{0,1,0,2,0,0})sps.ue(n);
    sps.msb(0,4);sps.ue(0);sps.msb(0,5);sps.trail();
    pps.ue(0);pps.ue(0);pps.msb(0,7);pps.ue(0);pps.ue(0);pps.ue(8);
    pps.msb(0,3);pps.ue(0);pps.ue(0);pps.msb(0,7);
    pps.msb(5,3); // signal disabled deblocking
    pps.msb(0,2);pps.ue(0);pps.msb(0,2);pps.trail();
    config.push_back(1);append(config,ptl);
    auto depth=std::uint8_t(ten?250:248);
    config.insert(config.end(),{240,0,252,253,depth,depth,0,0,15,3});
    unsigned type=32;
    for(auto b:{&vps,&sps,&pps}){
        auto n=nal(type,b->b);
        config.push_back(std::uint8_t(128+type++));be(config,1,2);
        be(config,unsigned(n.size()),2);append(config,n);
    }
    Bits idr;
    idr.msb(1);idr.msb(0);idr.ue(0);idr.ue(2);idr.ue(0);idr.trail();
    Cabac coder;
    using Color=std::array<int,3>;
    std::vector<Color> above(s.w/16);
    for(int y=0;y<height;y+=16){
        poll(s.stop);
        Color left{};
        for(int x=0;x<s.w;x+=16){
            auto& top=above[x/16];
            auto c=s.yuv(x+8,std::min(s.h-1,y+8));
            Color residual{};
            for(int i=0;i<3;++i){
                int pred=x&&y?(left[i]+top[i]+1)/2:x?left[i]:y?top[i]:128;
                residual[i]=(c[i]-pred)*(i?1:2);
            }
            left=top=c;
            coder.block(residual,x+16==s.w&&y+16==height);
        }
    }
    append(idr.b,coder.finish());
    auto n=nal(20,idr.b);
    be(data,unsigned(n.size()));append(data,n);
}
}
