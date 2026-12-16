#include "avif_direct.hpp"
#include "av1_color.hpp"
#include <algorithm>
#include <set>
namespace cpv {
namespace {
using Bytes=std::span<const std::uint8_t>;
[[noreturn]] void bad(const char* text){throw std::runtime_error(text);}
[[noreturn]] void unsupported(const char* text){throw AvifUnsupported(text);}
bool deferred_property(FourCC type){
    switch(type){
    case fourcc('a','u','x','C'):
    case fourcc('c','l','l','i'):case fourcc('m','d','c','v'):
    case fourcc('c','c','l','v'):case fourcc('a','m','v','e'):
    case fourcc('r','e','v','e'):case fourcc('n','d','w','t'):
        return true;
    default:return false;
    }
}
void validate_direct_scope(Bytes bytes,const AvifPrimary& primary){
    // The inspection/extraction parser intentionally retains a wider scope.
    // Revisit the bounded graph here, since it does not expose dependencies
    // and unrecognized nonessential properties through AvifPrimary.
    const auto file=parse_bmff(bytes);
    for(const auto& box:file.meta_children)
        if(box.type==fourcc('g','r','p','l'))unsupported("AVIF presentation groups deferred");
    const auto graph=parse_heif_properties(bytes);
    for(const auto& ref:graph.references){
        const bool target=std::find(ref.to.begin(),ref.to.end(),primary.id)!=ref.to.end();
        if(ref.from!=primary.id&&!target)continue;
        const auto* source=graph.items.find(ref.from);
        // Metadata describes the primary without replacing/compositing pixels.
        // Unknown references, including thumbnails in this stage, are deferred.
        if(ref.type==fourcc('c','d','s','c')&&ref.from!=primary.id&&target&&source&&
           (source->type==fourcc('E','x','i','f')||source->type==fourcc('m','i','m','e')))
            continue;
        unsupported("AVIF direct item dependency deferred");
    }
    for(const auto& association:graph.associations){
        if(association.item_id!=primary.id||!association.property_index)continue;
        const auto& box=graph.properties.at(association.property_index-1);
        if(deferred_property(box.type))
            unsupported("AVIF auxiliary/HDR presentation property deferred");
    }
    for(const auto& value:primary.transforms){
        if(const auto* aspect=std::get_if<HeifAspect>(&value)){
            if(!aspect->horizontal||aspect->horizontal!=aspect->vertical)
                unsupported("AVIF nonsquare pixel aspect deferred");
        }else unsupported("AVIF geometric transform deferred");
    }
}
void validate_item_scope(const AvifPrimary& primary){
    if(primary.config.delay_present)unsupported("AVIF config presentation delay deferred");
    for(const auto& obu:primary.config.obus){
        if(obu.temporal_id||obu.spatial_id||(obu.type!=1&&obu.type!=15))
            unsupported("AVIF config OBU semantics deferred");
    }
    for(const auto& obu:primary.obus){
        switch(obu.type){
        case 1:case 3:case 4:case 6:case 15:break;
        case 2:
            if(obu.payload_size)bad("AVIF temporal delimiter payload");
            break;
        default:unsupported("AVIF item metadata/reserved OBU deferred");
        }
    }
}
}
AvifDisplayColor resolve_avif_direct_color(const AvifPrimary& primary,const Av1Sequence& sequence){
    if(sequence.full_range>1||sequence.mono>1||sequence.sx>1||sequence.sy>sequence.sx)
        bad("AVIF display color context");
    AvifDisplayColor out{sequence.primaries,sequence.transfer,sequence.matrix,sequence.full_range};
    const HeifColor* nclx=nullptr;
    std::set<FourCC> seen;
    for(const auto& color:primary.colors){
        if(!seen.insert(color.type).second)bad("AVIF duplicate direct color declaration");
        if(color.type!=fourcc('n','c','l','x'))unsupported("AVIF ICC/unknown color management deferred");
        nclx=&color;
    }
    if(nclx){
        if(nclx->primaries>255||nclx->transfer>255||nclx->matrix>255)
            unsupported("AVIF extended color identifiers deferred");
        if(out.full_range!=unsigned(nclx->full_range))
            unsupported("AVIF conflicting nclx/sequence range");
        // Conservative decoder policy: complete unspecified values, preserve
        // an explicit value if the other side says unspecified, reject real
        // conflicts. Do not label every disagreement universally malformed.
        const auto merge=[](unsigned a,unsigned b){
            if(a!=2&&b!=2&&a!=b)unsupported("AVIF conflicting nclx/sequence color");
            return b==2?a:b;
        };
        out.primaries=merge(out.primaries,nclx->primaries);
        out.transfer=merge(out.transfer,nclx->transfer);
        out.matrix=merge(out.matrix,nclx->matrix);
    }
    if(out.primaries>255||out.transfer>255||out.matrix>255)
        unsupported("AVIF extended sequence color identifiers deferred");
    switch(out.transfer){
    case 1:case 2:case 4:case 5:case 6:case 7:case 13:case 14:case 15:break;
    default:unsupported("AVIF HDR/unsupported transfer deferred");
    }
    switch(out.matrix){
    case 0:case 1:case 2:case 4:case 5:case 6:case 7:case 9:break;
    default:unsupported("AVIF color matrix deferred");
    }
    if(out.matrix==0&&!sequence.mono&&(sequence.sx||sequence.sy))
        unsupported("AVIF identity color with subsampling deferred");
    return out;
}
Image decode_avif_direct_primary(Bytes bytes){
    const auto primary=parse_avif_primary(bytes);
    validate_direct_scope(bytes,primary);
    const auto headers=inspect_avif_item(primary);
    const auto color=resolve_avif_direct_color(primary,headers.sequence);
    auto raster=decode_avif_item_raster(primary);
    raster.sequence.primaries=color.primaries;
    raster.sequence.transfer=color.transfer;
    raster.sequence.matrix=color.matrix;
    raster.sequence.full_range=color.full_range;
    return av1_to_bgra(raster);
}
AvifDirectHeaders inspect_avif_item(const AvifPrimary& primary){
    validate_item_scope(primary);
    return inspect_avif_direct_headers(primary);
}
Av1NativeRaster decode_avif_item_raster(const AvifPrimary& primary){
    (void)inspect_avif_item(primary);
    try{
        // Reconstruction, all in-loop filters, superres and film grain use
        // bitstream semantics. Container display metadata must not affect
        // grain's identity-matrix path or any earlier AV1 operation.
        auto raster=decode_av1_native_raster(primary.data);
        validate_avif_direct_headers(primary,raster.sequence,raster.frame);
        if(raster.grain_pending||raster.planes[0].width!=primary.width||raster.planes[0].height!=primary.height)
            bad("AVIF native visible raster disagreement");
        return raster;
    }catch(const Av1SequenceUnsupported& error){throw AvifUnsupported(error.what());}
     catch(const Av1FrameUnsupported& error){throw AvifUnsupported(error.what());}
}
}
