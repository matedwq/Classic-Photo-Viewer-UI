#include "hevc_visible.hpp"
#include <iostream>
#include <stdexcept>
int main(){try{
    using namespace cpv;unsigned cases=0,invalid=0;
    for(unsigned depth:{8u,10u})for(unsigned chroma:{0u,1u}){
        HevcReconstruction im;im.bit_depth=depth;im.chroma=chroma;
        HevcSps s;auto& x=s.core.prefix;
        x.width=24;x.height=16;x.chroma=chroma;x.luma_depth=x.chroma_depth=depth;
        s.vui=HevcVui{};s.vui->display_window=true;s.vui->display_offsets={1,1,1,1};
        s.vui->signal_present=true;s.vui->full_range=true;s.vui->matrix=1;
        for(unsigned c=0;c<(chroma?3u:1u);++c){
            auto& p=im.planes[c];p.width=24/(c?2:1);p.height=16/(c?2:1);
            for(unsigned j=0;j<p.height;++j)for(unsigned i=0;i<p.width;++i)
                p.samples.push_back(static_cast<std::uint16_t>((17*c+13*j+5*i)% (1u<<depth)));
        }
        for(unsigned l:{0u,1u,2u})for(unsigned r:{0u,1u,3u})
        for(unsigned t:{0u,1u})for(unsigned b:{0u,2u}){
            x.left=l;x.right=r;x.top=t;x.bottom=b;
            unsigned unit=chroma?2:1;
            x.display_width=x.width-(l+r)*unit;x.display_height=x.height-(t+b)*unit;
            auto v=hevc_conformance_crop(im,s);
            if(v.bit_depth!=depth||v.chroma!=chroma||!v.vui||!v.vui->full_range||
               !v.vui->display_window||v.vui->display_offsets!=s.vui->display_offsets)return 1;
            for(unsigned c=0;c<(chroma?3u:1u);++c){
                const auto& p=v.planes[c];const auto& src=im.planes[c];unsigned scale=c?2:1;
                if(p.width!=x.display_width/scale||p.height!=x.display_height/scale||
                   p.samples.size()!=std::size_t(p.width)*p.height)return 1;
                for(unsigned j=0;j<p.height;++j)for(unsigned i=0;i<p.width;++i)
                    if(p.samples[std::size_t(j)*p.width+i]!=src.samples[std::size_t(j+t*unit/scale)*src.width+i+l*unit/scale])return 1;
            }
            ++cases;
        }
        x.left=x.right=x.top=x.bottom=0;x.display_width=x.width;x.display_height=x.height;
        auto bad=[&](HevcReconstruction p,HevcSps q){
            try{(void)hevc_conformance_crop(std::move(p),q);}catch(const std::runtime_error&){++invalid;return;}
            throw std::runtime_error("invalid crop accepted");
        };
        auto q=s;q.core.prefix.left=0xffffffffu;bad(im,q);
        q=s;q.core.prefix.bottom=16;bad(im,q);
        q=s;--q.core.prefix.display_width;bad(im,q);
        q=s;q.core.prefix.separate_plane=true;bad(im,q);
        auto p=im;p.planes[0].samples.pop_back();bad(p,s);
        p=im;p.planes[0].samples.back()=65535;bad(p,s);
        p=im;p.bit_depth=12;bad(p,s);
        p=im;p.planes[0].width=1;bad(p,s);
    }
    std::cout<<"HEVC visible conformance crop "<<cases<<" exact cases; "<<invalid<<" invalid rejected PASS\n";
    return cases==144&&invalid==32?0:1;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
