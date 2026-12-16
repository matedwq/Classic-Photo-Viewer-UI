#include "hevc_visible.hpp"
#include <algorithm>
#include <stdexcept>
#include <utility>
namespace cpv {
HevcVisiblePicture hevc_conformance_crop(HevcReconstruction image,const HevcSps& sps){
    const auto& x=sps.core.prefix;
    const unsigned w=x.width,h=x.height,depth=x.luma_depth,chroma=x.chroma;
    if(!w||!h||w>30000||h>30000||chroma>1||x.separate_plane||
       (depth!=8&&depth!=10)||image.bit_depth!=depth||image.chroma!=chroma||
       (chroma&&(w%2||h%2||x.chroma_depth!=depth)))
        throw std::runtime_error("HEVC visible format");
    const auto count=std::uint64_t(w)*h;
    if(count+(chroma?count/2:0)>256ULL*1024*1024)
        throw std::runtime_error("HEVC visible resource limit");
    const unsigned unit=chroma?2:1,comps=chroma?3:1,maximum=(1u<<depth)-1;
    const auto cutw=(std::uint64_t(x.left)+x.right)*unit;
    const auto cuth=(std::uint64_t(x.top)+x.bottom)*unit;
    if(cutw>=w||cuth>=h||x.display_width!=w-cutw||x.display_height!=h-cuth)
        throw std::runtime_error("HEVC conformance window");
    // Check every coded sample and dimension before compaction, even if cropped.
    for(unsigned c=0;c<3;++c){
        const auto& p=image.planes[c];const unsigned scale=c?2:1;
        if(c>=comps){
            if(p.width||p.height||!p.samples.empty())throw std::runtime_error("HEVC visible unexpected plane");
            continue;
        }
        if(p.width!=w/scale||p.height!=h/scale||
           p.samples.size()!=std::size_t(p.width)*p.height||
           std::any_of(p.samples.begin(),p.samples.end(),[&](auto v){return v>maximum;}))
            throw std::runtime_error("HEVC visible plane");
    }
    // Compact in place: destination is never later than its source sample.
    // No additional full-frame allocation; chroma keeps its native bit depth.
    for(unsigned c=0;c<comps;++c){
        auto& p=image.planes[c];unsigned scale=c?2:1;
        unsigned left=x.left*unit/scale,top=x.top*unit/scale;
        unsigned dw=x.display_width/scale,dh=x.display_height/scale;
        if(left||top||dw!=p.width||dh!=p.height){
            for(unsigned j=0;j<dh;++j)for(unsigned i=0;i<dw;++i)
                p.samples[std::size_t(j)*dw+i]=p.samples[std::size_t(j+top)*p.width+left+i];
            p.samples.resize(std::size_t(dw)*dh);p.width=dw;p.height=dh;
        }
    }
    return {depth,chroma,std::move(image.planes),sps.vui};
}
HevcVisiblePicture reconstruct_hevc_visible(const HevcPicture& picture){
    return hevc_conformance_crop(reconstruct_hevc_filtered(picture),picture.sps);
}
} // namespace cpv
