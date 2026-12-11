#include "hevc_picture_deblock.hpp"
#include <iostream>
#include <stdexcept>
int main(){try{
    using namespace cpv;unsigned samples=0,invalid=0;
    for(unsigned depth:{8u,10u})for(unsigned chroma:{0u,1u})for(bool vertical:{true,false}){
        HevcDeblockMap m(32,32,depth);
        for(unsigned y=0;y<32;y+=16)for(unsigned x=0;x<32;x+=16){
            m.set_cu_qp(x,y,4,51);m.mark_tu(x,y,4);
        }
        if(m.strength(16,4,true)!=2||m.strength(8,4,true)||m.qp(31,31)!=51)return 1;
        HevcReconstruction image;image.bit_depth=depth;image.chroma=chroma;int s=1<<(depth-8);
        for(unsigned c=0;c<(chroma?3u:1u);++c){
            auto& p=image.planes[c];p.width=p.height=c?16:32;
            for(unsigned y=0;y<p.height;++y)for(unsigned x=0;x<p.width;++x)
                p.samples.push_back(static_cast<std::uint16_t>(((vertical?x:y)<p.width/2?100:104)*s));
        }
        auto original=image;auto none=hevc_deblock_planes(image,m,{true,0,0,0,0});
        if(none.changed_writes[0]||image.planes[0].samples!=original.planes[0].samples)return 1;
        auto stats=hevc_deblock_planes(image,m,{false,0,0,0,0});
        for(unsigned c=0;c<(chroma?3u:1u);++c){
            if(!stats.changed_writes[c])return 1;
            const auto& p=image.planes[c];const auto& before=original.planes[c];
            for(unsigned y=0;y<p.height;++y)for(unsigned x=0;x<p.width;++x){
                auto i=std::size_t(y)*p.width+x;auto v=p.samples[i];unsigned n=vertical?x:y,mid=p.width/2;
                if(v<100*s||v>104*s||(n+3<mid||n>=mid+3|| (c&&(n+1<mid||n>mid)))&&v!=before.samples[i])return 1;
                ++samples;
            }
        }
    }
    auto bad=[&](auto f){try{f();}catch(const std::runtime_error&){++invalid;}};
    bad([]{HevcDeblockMap m(7,8,8);});
    bad([]{HevcDeblockMap m(16,16,12);});
    bad([]{HevcDeblockMap m(16,16,8);m.validate();});
    bad([]{HevcDeblockMap m(16,16,8);m.set_cu_qp(0,0,4,0);m.set_cu_qp(0,0,3,0);});
    bad([]{HevcDeblockMap m(16,16,8);m.mark_tu(12,0,3);});
    bad([]{HevcDeblockMap m(16,16,8);m.set_cu_qp(0,0,4,-1);});
    if(invalid!=6)return 1;
    std::cout<<"HEVC picture deblock "<<samples<<" bounded analytic samples; 6 invalid rejected PASS\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
