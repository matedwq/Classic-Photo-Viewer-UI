#include "hevc_color.hpp"
#include <iostream>
#include <stdexcept>
int main(){try{
    unsigned id;
    while(std::cin>>id){
        cpv::HevcVisiblePicture p;cpv::HevcColorConfig c;unsigned w,h,full;
        if(!(std::cin>>p.bit_depth>>p.chroma>>w>>h>>c.matrix>>full>>c.location)||
           (p.bit_depth!=8&&p.bit_depth!=10)||p.chroma>1||!w||!h||w>64||h>64||full>1)return 2;
        c.full_range=bool(full);
        for(unsigned k=0;k<(p.chroma?3u:1u);++k){
            auto& q=p.planes[k];unsigned s=k?2:1;q.width=(w+s-1)/s;q.height=(h+s-1)/s;
            q.samples.resize(std::size_t(q.width)*q.height);
            for(auto& n:q.samples){unsigned v;if(!(std::cin>>v)||v>=(1u<<p.bit_depth))return 2;n=static_cast<std::uint16_t>(v);}
        }
        auto im=cpv::hevc_to_bgra(p,c);
        std::cout<<id;for(auto v:im.pixels)std::cout<<' '<<unsigned(v);std::cout<<'\n';
    }
    return std::cin.eof()?0:2;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
