#include "thumbnail_avif.hpp"
#include "avif_raster.hpp"
#include "flat_raster.hpp"
#include <algorithm>
#include <map>
#include <optional>
#include <set>
#include <utility>

namespace cpv {
namespace {
using Bytes=std::span<const std::uint8_t>;
using U=std::uint64_t;
constexpr auto av01=fourcc('a','v','0','1'),thmb=fourcc('t','h','m','b');
constexpr U input_cap=64ULL*1024*1024,source_cap=16ULL*1024*1024;
[[noreturn]] void invalid(const char* why){throw ThumbnailError(ThumbnailFailure::invalid,why);}
[[noreturn]] void budget(const char* why){throw ThumbnailError(ThumbnailFailure::budget,why);}
void charge(U& used,U count,U maximum,const char* why){
    if(used>maximum||count>maximum-used)budget(why);
    used+=count;
}
U geometry(unsigned width,unsigned height,U maximum,const ThumbnailLimits& limits){
    if(!width||!height)invalid("Thumbnail AVIF empty geometry");
    if(width>limits.source_axis||height>limits.source_axis||U(width)*height>maximum)
        budget("Thumbnail AVIF source geometry budget");
    return U(width)*height;
}
class Geometry {
    Bytes bytes_;
    const HeifProperties& graph_;
    std::map<std::uint32_t,HeifSpatial> cache_;
public:
    Geometry(Bytes bytes,const HeifProperties& graph):bytes_(bytes),graph_(graph){}
    HeifSpatial get(std::uint32_t id,std::uint32_t root=0){
        if(const auto it=cache_.find(id);it!=cache_.end())return it->second;
        const auto* item=graph_.items.find(id);
        if(!item||!item->located)invalid("Thumbnail AVIF item location");
        std::optional<HeifSpatial> result;
        for(const auto& association:graph_.associations){
            if(association.item_id!=id||!association.property_index)continue;
            if(association.property_index>graph_.properties.size())invalid("Thumbnail AVIF property index");
            const auto& property=graph_.properties[association.property_index-1];
            if(property.type!=fourcc('i','s','p','e'))continue;
            if(result)invalid("Thumbnail AVIF duplicate ispe");
            result=std::get<HeifSpatial>(parse_heif_property(bytes_,property));
        }
        if(!result&&root&&id!=root){
            for(const auto& r:graph_.references)if(r.from==id&&r.type==fourcc('a','u','x','l')&&
               std::find(r.to.begin(),r.to.end(),root)!=r.to.end())return get(root);
        }
        if(!result)invalid("Thumbnail AVIF missing ispe");
        cache_.emplace(id,*result);return *result;
    }
};
struct Admission {U pixels{},largest{},coded_bytes{};};
Admission admit(const HeifProperties& graph,Geometry& sizes,std::uint32_t root,
                const ThumbnailLimits& limits){
    Admission result;std::vector<std::pair<std::uint32_t,unsigned>> pending{{root,0}};
    for(std::size_t at=0;at<pending.size();++at){
        const auto [id,depth]=pending[at];
        if(depth>2||pending.size()>limits.metadata_entries)budget("Thumbnail AVIF selected graph budget");
        const auto size=sizes.get(id,root);
        const auto pixels=geometry(size.width,size.height,limits.source_pixels,limits);
        charge(result.pixels,pixels,limits.decode_work_pixels,"Thumbnail AVIF decode work budget");
        result.largest=std::max(result.largest,pixels);
        const auto* item=graph.items.find(id);
        if(item&&item->type==av01)
            charge(result.coded_bytes,item->total_size,2*limits.input_bytes,"Thumbnail AVIF coded inspection budget");
        for(const auto& reference:graph.references){
            if(reference.type==fourcc('d','i','m','g')&&reference.from==id)
                for(auto child:reference.to)pending.emplace_back(child,depth+1);
            if(reference.type==fourcc('a','u','x','l')&&
               std::find(reference.to.begin(),reference.to.end(),id)!=reference.to.end())
                pending.emplace_back(reference.from,depth+1);
            if(pending.size()>limits.metadata_entries)budget("Thumbnail AVIF selected graph budget");
        }
    }
    return result;
}
bool suitable(const AvifImageInfo& preview,const AvifImageInfo& primary,unsigned edge){
    if(preview.alpha!=primary.alpha||preview.grid_rows||preview.grid_columns)return false;
    if(U(preview.width)*preview.height>=U(primary.width)*primary.height)return false;
    const auto w=preview.output_width,h=preview.output_height;
    const auto mw=primary.output_width,mh=primary.output_height;
    if(w>mw||h>mh||std::max(w,h)<std::min(edge,std::max(mw,mh)))return false;
    const U a=U(w)*mh,b=U(h)*mw;
    return a>b?a-b<=std::max(mw,mh):b-a<=std::max(mw,mh);
}
void agree(const Admission& admitted,const AvifImageInfo& native){
    if(native.base_preview&&admitted.pixels>=native.decode_work_pixels&&
       admitted.largest>=native.max_decoded_item_pixels)return;
    const U implicit_alpha=native.alpha&&!native.alpha_id?U(native.width)*native.height:0;
    if(admitted.pixels+implicit_alpha!=native.decode_work_pixels||admitted.largest!=native.max_decoded_item_pixels)
        invalid("Thumbnail AVIF native work admission disagreement");
}
} // namespace

AvifThumbnailImage decode_avif_thumbnail(Bytes bytes,std::uint32_t requested_edge,
    const ThumbnailLimits& limits,ThumbnailCancellation cancellation,unsigned workers){
    cancellation.check();
    if(!requested_edge)invalid("Thumbnail AVIF requested edge is zero");
    if(!limits.input_bytes||limits.input_bytes>input_cap||bytes.empty()||bytes.size()>limits.input_bytes||
       !limits.source_pixels||limits.source_pixels>source_cap||!limits.jpeg_coded_pixels||
       limits.jpeg_coded_pixels>input_cap||!limits.decode_work_pixels||limits.decode_work_pixels>4*input_cap||
       !limits.source_axis||limits.source_axis>65536||!limits.output_edge||limits.output_edge>1024||
       !limits.metadata_entries||limits.metadata_entries>4096||!limits.frames||limits.frames>4096)
        budget("Thumbnail AVIF admission configuration/input budget");
    const auto edge=std::min(requested_edge,limits.output_edge);
    if(bytes.size()>=16&&bytes[8]=='m'&&bytes[9]=='i'&&bytes[10]=='f'&&bytes[11]=='3'&&!parse_bmff(bytes).meta){
        const auto primary=inspect_avif_for_display(bytes);
        (void)geometry(primary.width,primary.height,limits.source_pixels,limits);
        AvifThumbnailImage result;
        result.primary_id=result.selected_id=1;
        result.source_width=primary.width;result.source_height=primary.height;
        charge(result.admitted_work_pixels,primary.decode_work_pixels,limits.decode_work_pixels,"Compact AVIF work");
        cancellation.check();result.image=decode_avif_base(bytes,workers,&result.partial);return result;
    }
    auto graph=parse_heif_properties(bytes);remove_avif_depth_references(bytes,graph);
    U entries=graph.items.items.size();
    charge(entries,graph.properties.size(),limits.metadata_entries,"Thumbnail AVIF metadata budget");
    charge(entries,graph.associations.size(),limits.metadata_entries,"Thumbnail AVIF metadata budget");
    for(const auto& reference:graph.references)
        charge(entries,1+reference.to.size(),limits.metadata_entries,"Thumbnail AVIF metadata budget");
    Geometry sizes(bytes,graph);const auto primary_id=graph.items.primary_id;
    const auto declared=sizes.get(primary_id);
    if(U(declared.width)*declared.height>(64ull<<20)&&limits.jpeg_coded_pixels>=(64ull<<20)){
        (void)geometry(declared.width,declared.height,1ull<<30,limits);
        AvifThumbnailImage result;result.primary_id=result.selected_id=primary_id;
        result.source_width=declared.width;result.source_height=declared.height;
        auto flat=avif_tiled_mono(bytes,result.admitted_work_pixels,
            std::min<U>(limits.decode_work_pixels,64ull<<20),std::min<U>(source_cap,limits.source_pixels),
            [](const void* c){static_cast<const ThumbnailCancellation*>(c)->check();},&cancellation);
        const auto region=flat.overview(edge);
        const U cost=flat.gray->solid>=0?U(region.targetWidth)*region.targetHeight:U(flat.width)*flat.height;
        charge(result.admitted_work_pixels,cost,limits.decode_work_pixels,"AVIF tile output work");
        result.image=flat_region(TiffInput{bytes},flat,region);
        cancellation.check();return result;
    }
    (void)geometry(declared.width,declared.height,limits.jpeg_coded_pixels,limits);
    // Reuse complete native header/presentation validation, including primary
    // alpha and ordered transforms, without decoding its entropy payload.
    cancellation.check();const auto primary=inspect_avif_for_display(bytes);
    AvifThumbnailImage result;result.primary_id=primary_id;result.source_width=primary.width;result.source_height=primary.height;
    struct Candidate {std::uint32_t id;U pixels;};
    std::vector<Candidate> candidates;std::set<std::uint32_t> seen;
    for(const auto& reference:graph.references){
        if(reference.type!=thmb||reference.from==primary_id||
           reference.to!=std::vector<std::uint32_t>{primary_id}||!seen.insert(reference.from).second)continue;
        const auto* item=graph.items.find(reference.from);
        if(!item||!item->located||item->type!=av01)continue;
        if(seen.size()>std::min(limits.frames,64u))budget("Thumbnail AVIF preview count budget");
        try{
            const auto size=sizes.get(item->id);
            const auto pixels=geometry(size.width,size.height,limits.source_pixels,limits);
            if(pixels<U(primary.width)*primary.height)candidates.push_back({item->id,pixels});
        }catch(const std::runtime_error&){} // unusable optional metadata
    }
    std::sort(candidates.begin(),candidates.end(),[](const auto& a,const auto& b){
        return a.pixels<b.pixels||(a.pixels==b.pixels&&a.id<b.id);
    });
    U inspection_bytes=bytes.size();
    for(const auto& candidate:candidates){
        cancellation.check();
        Admission admitted;AvifImageInfo info;
        try{
            admitted=admit(graph,sizes,candidate.id,limits);
            if(admitted.coded_bytes>2*limits.input_bytes-inspection_bytes)break;
            inspection_bytes+=admitted.coded_bytes;
            info=inspect_avif_image_item(bytes,candidate.id);agree(admitted,info);
            if(!suitable(info,primary,edge))continue;
        }catch(const std::runtime_error&){continue;}
        charge(result.admitted_work_pixels,admitted.pixels,limits.decode_work_pixels,"Thumbnail AVIF attempted decode work budget");
        try{
            result.image=decode_avif_image_item(bytes,candidate.id);
            cancellation.check();result.selected_id=candidate.id;result.embedded=true;return result;
        }catch(const ThumbnailError&){throw;}
        catch(const std::runtime_error&){} // malformed optional coded preview
    }
    cancellation.check();
    if(primary.grid_rows&&!primary.alpha&&limits.source_pixels==source_cap&&
       U(primary.width)*primary.height>source_cap&&U(primary.width)*primary.height<=24*1024*1024&&
       primary.depth==8&&primary.sx&&primary.sy&&limits.resize_taps>=2*U(primary.width)*primary.height){
        // Never allocate a full BGRA canvas for a large opaque 4:2:0 grid.
        // Keep per-tile admission unchanged; the larger canvas is YUV only.
        for(auto& ref:graph.references)if(ref.from==primary_id&&ref.type==fourcc('d','i','m','g')){
            for(auto id:ref.to){
                auto size=sizes.get(id);(void)geometry(size.width,size.height,limits.source_pixels,limits);
            }
        }
        charge(result.admitted_work_pixels,primary.decode_work_pixels,limits.decode_work_pixels,"AVIF grid work");
        result.image=decode_avif_grid_reduced(bytes,edge,workers);result.selected_id=primary_id;
        cancellation.check();return result;
    }
    const auto admitted=admit(graph,sizes,primary_id,limits);agree(admitted,primary);
    charge(result.admitted_work_pixels,primary.decode_work_pixels,limits.decode_work_pixels,"Thumbnail AVIF primary fallback work budget");
    result.image=decode_avif_base(bytes,workers,&result.partial);cancellation.check();result.selected_id=primary_id;return result;
}
} // namespace cpv
