#include "avc.hpp"
#include <algorithm>

namespace cpv {
Image decode_avci(std::span<const std::uint8_t> file,std::uint64_t limit,unsigned workers){
    auto typed=parse_heif_for_display(file);
    const auto& graph=typed.graph;
    const auto id=graph.items.primary_id;
    auto props=select_heif_image_properties(typed,id,false,true);
    for(const auto& ref:graph.references){
        if((ref.from==id&&(ref.type==fourcc('p','r','e','m')||ref.type==fourcc('d','i','m','g')))||
           (ref.type==fourcc('a','u','x','l')&&std::ranges::find(ref.to,id)!=ref.to.end()))
            throw HeifUnsupported("AVCI dependent image");
    }
    std::span<const std::uint8_t> config;
    for(const auto& a:graph.associations)if(a.item_id==id&&a.property_index){
        const auto& box=graph.properties.at(a.property_index-1);
        if(box.type!=fourcc('a','v','c','C'))continue;
        if(!config.empty()||!box.payload_size)throw HeifUnsupported("AVCI decoder configuration");
        config=file.subspan(box.payload_offset,box.payload_size);
    }
    if(props.pixel_info&&(props.pixel_info->depths.size()!=3||
       std::ranges::any_of(props.pixel_info->depths,[](auto n){return n!=8;})))
        throw HeifUnsupported("AVCI channel depths");
    const auto& item=*graph.items.find(id);
    if(config.empty()||!item.total_size||item.total_size>(64u<<20)||item.extents.empty())
        throw HeifUnsupported("AVCI configuration or size");
    std::vector<std::uint8_t> copy;
    std::span<const std::uint8_t> sample;
    if(item.extents.size()==1)sample=file.subspan(item.extents[0].offset,item.extents[0].size);
    else{
        copy.reserve(item.total_size);
        for(auto e:item.extents){
            const auto chunk=file.subspan(e.offset,e.size);
            copy.insert(copy.end(),chunk.begin(),chunk.end());
        }
        sample=copy;
    }
    auto pic=decode_avc_intra(config,sample,props.spatial->width,props.spatial->height,limit);
    auto color=resolve_heif_color(pic.vui,props.nclx);
    return apply_heif_transforms(render_heif_srgb(pic,color,file,props.icc,workers),props);
}
} // namespace cpv
