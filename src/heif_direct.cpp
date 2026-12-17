#include "heif_direct.hpp"
#include "heif_icc.hpp"
#include "hevc_substreams.hpp"
#include <algorithm>
#include <utility>
namespace cpv {
namespace {
[[noreturn]] void malformed(const char* s){throw std::runtime_error(s);}
[[noreturn]] void unsupported(const char* s){throw HeifUnsupported(s);}
template<class T>void once(const T*& p,const T* value){
    if(p)malformed("HEIF duplicate selected property");p=value;
}
}
HeifDirectProperties select_heif_image_properties(const HeifTyped& h,std::uint32_t id,bool grid){
    const auto* item=h.graph.items.find(id);
    if(!item||!item->located)malformed("HEIF selected item missing/location");
    if(item->type!=(grid?fourcc('g','r','i','d'):fourcc('h','v','c','1')))unsupported("HEIF selected item type");
    if(h.values.size()!=h.graph.properties.size())malformed("HEIF property table mismatch");
    HeifDirectProperties p;const HeifAspect* aspect=nullptr;
    bool rotation=false,mirror=false,crop=false;
    for(const auto& a:h.graph.associations)if(a.item_id==id){
        if(!a.property_index){if(a.essential)malformed("HEIF essential zero index");continue;}
        if(a.property_index>h.values.size())malformed("HEIF selected property index");
        const auto& v=h.values[a.property_index-1];
        if(auto* q=std::get_if<HevcConfig>(&v))once(p.config,q);
        else if(auto* q=std::get_if<HeifSpatial>(&v))once(p.spatial,q);
        else if(auto* q=std::get_if<HeifPixelInfo>(&v))once(p.pixel_info,q);
        else if(auto* q=std::get_if<HeifColor>(&v)){
            if(q->type==fourcc('n','c','l','x'))once(p.nclx,q);
            else if(q->type==fourcc('p','r','o','f')||q->type==fourcc('r','I','C','C')){
                if(q->profile.size<132||q->profile.size>4*1024*1024)unsupported("HEIF ICC profile size");
                once(p.icc,q);
            }
            else unsupported("HEIF unknown colour declaration");
        }else if(auto* q=std::get_if<HeifAspect>(&v)){
            once(aspect,q);if(!q->horizontal||q->horizontal!=q->vertical)unsupported("HEIF nonsquare pixel aspect");
        }else if(std::holds_alternative<HeifRotation>(v)){
            if(rotation)malformed("HEIF duplicate rotation");rotation=true;p.transforms.push_back(&v);
        }else if(std::holds_alternative<HeifMirror>(v)){
            if(mirror)malformed("HEIF duplicate mirror");mirror=true;p.transforms.push_back(&v);
        }else if(std::holds_alternative<HeifAperture>(v)){
            if(crop)malformed("HEIF duplicate aperture");crop=true;p.transforms.push_back(&v);
        }else if(std::holds_alternative<HeifAux>(v))unsupported("HEIF auxiliary item pending");
        else if(a.essential)unsupported("HEIF unknown essential property");
    }
    if(!p.spatial||(!grid&&!p.config)||(grid&&p.config))malformed("HEIF missing/invalid hvcC/ispe");
    return p;
}
HeifDirectProperties select_heif_direct(const HeifTyped& h,std::uint32_t id){
    const auto* item=h.graph.items.find(id);
    if(!item||!item->located)malformed("HEIF selected item missing/location");
    if(item->type!=fourcc('h','v','c','1'))unsupported("HEIF selected item not direct hvc1");
    if(h.values.size()!=h.graph.properties.size())malformed("HEIF property table mismatch");
    for(const auto& r:h.graph.references){
        const bool target=std::find(r.to.begin(),r.to.end(),id)!=r.to.end();
        if((r.type==fourcc('a','u','x','l')&&target)||
           ((r.type==fourcc('d','i','m','g')||r.type==fourcc('p','r','e','m'))&&(r.from==id||target)))
            unsupported("HEIF dependency composition pending");
    }
    return select_heif_image_properties(h,id,false);
}
HevcColorConfig resolve_heif_color(const std::optional<HevcVui>& vui,const HeifColor* nclx){
    auto out=hevc_vui_color(vui);
    if(!nclx)return out;
    if(nclx->type!=fourcc('n','c','l','x')||nclx->matrix>255||nclx->primaries>255||nclx->transfer>255)
        unsupported("HEIF unsupported colour declaration");
    // Initial conservative policy: a specified conflicting declaration is
    // explicitly unsupported, not silently interpreted. Unspecified CICP=2
    // does not override a specified value. Explicit VUI range must agree.
    if(vui&&vui->signal_present&&out.full_range!=nclx->full_range)
        unsupported("HEIF conflicting nclx/VUI range");
    auto merge=[](unsigned a,unsigned b){
        if(a!=2&&b!=2&&a!=b)unsupported("HEIF conflicting nclx/VUI colour");
        return b==2?a:b;
    };
    out.matrix=merge(out.matrix,nclx->matrix);
    out.primaries=merge(out.primaries,nclx->primaries);
    out.transfer=merge(out.transfer,nclx->transfer);
    out.full_range=nclx->full_range;
    return out;
}
void validate_heif_direct_geometry(const HeifDirectProperties& p,const HevcSpsPrefix& s){
    if(!p.config||!p.spatial)malformed("HEIF missing direct properties");
    if(p.config->chroma_format!=s.chroma||p.config->luma_depth!=s.luma_depth||
       (s.chroma&&p.config->chroma_depth!=s.chroma_depth))
        malformed("HEIF hvcC/SPS format mismatch");
    if(p.spatial->width!=s.display_width||p.spatial->height!=s.display_height)
        unsupported("HEIF ispe/visible SPS geometry mismatch");
    if(p.pixel_info){
        const auto& d=p.pixel_info->depths;
        if(d.size()!=(s.chroma?3u:1u)||d[0]!=s.luma_depth||
           (s.chroma&&(d[1]!=s.chroma_depth||d[2]!=s.chroma_depth)))
            malformed("HEIF pixi/SPS format mismatch");
    }
}
Image decode_heif_direct(std::span<const std::uint8_t> bytes,const HeifTyped& h,std::uint32_t id,unsigned workers){
    auto p=select_heif_direct(h,id);
    auto coded=parse_hevc_picture(bytes,*h.graph.items.find(id),*p.config);
    if(!inspect_hevc_scope(coded).initial_candidate())unsupported("HEIF HEVC scope deferred");
    validate_heif_direct_geometry(p,coded.sps.core.prefix);
    auto color=resolve_heif_color(coded.sps.vui,p.nclx);
    auto im=hevc_to_bgra(reconstruct_hevc_visible(coded),color,workers);
    heif_icc_to_srgb(im,bytes,p.icc,workers);
    return apply_heif_transforms(std::move(im),p);
}
Image apply_heif_transforms(Image im,const HeifDirectProperties& p){
    for(auto* v:p.transforms){
        if(auto* q=std::get_if<HeifAperture>(v))im=heif_crop(std::move(im),*q);
        else if(auto* q=std::get_if<HeifRotation>(v))im=heif_rotate(std::move(im),*q);
        else if(auto* q=std::get_if<HeifMirror>(v))im=heif_mirror(std::move(im),*q);
    }
    return im;
}
Image decode_heif_direct_primary(std::span<const std::uint8_t> bytes){
    const auto h=parse_heif_typed(bytes);
    return decode_heif_direct(bytes,h,h.graph.items.primary_id);
}
} // namespace cpv
