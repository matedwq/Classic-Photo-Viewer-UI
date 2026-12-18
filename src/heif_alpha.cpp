#include "heif_alpha.hpp"
#include "heif_icc.hpp"
#include "hevc_substreams.hpp"
#include <algorithm>
#include <utility>
#include <set>
namespace cpv {
namespace {
constexpr auto auxl=fourcc('a','u','x','l'),prem=fourcc('p','r','e','m'),dimg=fourcc('d','i','m','g');
constexpr auto hvc1=fourcc('h','v','c','1'),grid=fourcc('g','r','i','d');
[[noreturn]] void bad(const char* s){throw std::runtime_error(s);}
[[noreturn]] void defer(const char* s){throw HeifUnsupported(s);}
bool has(const HeifReference& r,std::uint32_t id){return std::find(r.to.begin(),r.to.end(),id)!=r.to.end();}
const HeifAux* auxiliary(const HeifTyped& h,std::uint32_t id){
    if(h.values.size()!=h.graph.properties.size())bad("HEIF alpha property table mismatch");
    const HeifAux* out=nullptr;
    for(const auto& a:h.graph.associations)if(a.item_id==id){
        if(a.property_index>h.values.size()||(!a.property_index&&a.essential))bad("HEIF alpha property index");
        if(a.property_index)if(auto* q=std::get_if<HeifAux>(&h.values[a.property_index-1])){
            if(out)bad("HEIF duplicate auxC");out=q;
        }
    }
    return out;
}
bool alpha_type(const HeifAux& a){
    return a.type=="urn:mpeg:hevc:2015:auxid:1"||
           a.type=="urn:mpeg:mpegB:cicp:systems:auxiliary:alpha";
}
HevcVisiblePicture direct_samples(std::span<const std::uint8_t> bytes,const HeifTyped& h,
    std::uint32_t id,const HeifDirectProperties& props,bool opacity,HevcColorConfig& color){
    auto coded=parse_hevc_picture(bytes,*h.graph.items.find(id),*props.config);
    if(!inspect_hevc_scope(coded).initial_candidate())defer("HEIF alpha/direct HEVC scope");
    validate_heif_direct_geometry(props,coded.sps.core.prefix);
    if(opacity){
        if(coded.sps.core.prefix.chroma!=0)defer("HEIF opacity must be monochrome");
    }else color=resolve_heif_color(coded.sps.vui,props.nclx);
    return reconstruct_hevc_visible(coded);
}
struct Layer {HevcVisiblePicture samples;HevcColorConfig color;HeifDirectProperties props;};
Layer layer(std::span<const std::uint8_t> bytes,const HeifTyped& h,std::uint32_t id,bool opacity,unsigned workers){
    const auto* item=h.graph.items.find(id);
    if(!item)bad("HEIF alpha layer missing");
    Layer l;
    if(item->type==hvc1){
        l.props=select_heif_direct(h,id);
        if(opacity&&!l.props.transforms.empty())defer("HEIF opacity-local transforms pending");
        l.samples=direct_samples(bytes,h,id,l.props,opacity,l.color);
    }else if(item->type==grid){
        auto p=select_heif_grid(bytes,h,id);
        if(opacity&&!p.properties.transforms.empty())defer("HEIF opacity-local transforms pending");
        l.props=p.properties;
        auto v=decode_heif_grid_samples(bytes,h,p,opacity,workers);
        l.samples=std::move(v.picture);l.color=v.color;
    }else defer("HEIF alpha/master item type");
    return l;
}
}
namespace {
struct Layers {std::uint32_t alpha{},gain{},tone{};};
// Some HEICs describe the same gain map twice: Apple auxl and an
// optional ISO tmap derived from [base, gain]. Neither edge is needed
// to display SDR. Remove only the pair validated by select_layers.
void strip_enhancement(HeifTyped& h,const Layers& layers){
    if(!layers.gain)return;
    std::erase_if(h.graph.references,[&](const auto& r){
        return (r.type==auxl&&r.from==layers.gain)||
               (layers.tone&&r.type==dimg&&r.from==layers.tone);
    });
}
bool metadata_edge(const HeifTyped& h,const HeifReference& r,std::uint32_t target){
    if(r.type!=fourcc('c','d','s','c')||r.from==target||!has(r,target))return false;
    auto source=h.graph.items.find(r.from);
    return source&&(source->type==fourcc('m','i','m','e')||source->type==fourcc('E','x','i','f'));
}
void validate_gain_grid(std::span<const std::uint8_t> bytes,const HeifTyped& h,
                        std::uint32_t master,const Layers& layers){
    const auto gain=layers.gain;
    // Isolate the known auxiliary role for the ordinary flat-grid validator.
    // Keep all grid tile dependencies and other properties visible to it.
    auto view=h;
    strip_enhancement(view,layers);
    std::erase_if(view.graph.associations,[&](const auto& a){
        return a.item_id==gain&&a.property_index&&
            std::holds_alternative<HeifAux>(view.values[a.property_index-1]);
    });
    const auto plan=select_heif_grid(bytes,view,gain);
    unsigned depth=0;
    auto check_depth=[&](const HeifPixelInfo* pix){
        if(pix&&(pix->depths.size()!=1||pix->depths.front()!=depth))bad("HEIF gain map pixi mismatch");
    };
    // SDR presentation needs no gain pixels or second decoded canvas.
    std::set<std::uint32_t> seen;
    for(auto tile:plan.tiles){
        if(!seen.insert(tile).second)continue;
        if(tile==master||!view.graph.items.find(tile)->total_size)bad("HEIF invalid gain map tile");
        const auto p=select_heif_image_properties(view,tile,false);
        const auto& c=*p.config;
        if(c.chroma_format!=0||(c.luma_depth!=8&&c.luma_depth!=10))defer("HEIF gain map tile format");
        if(depth&&depth!=c.luma_depth)bad("HEIF mixed gain map depths");
        depth=c.luma_depth;
        check_depth(p.pixel_info);
    }
    check_depth(plan.properties.pixel_info);
}
Layers select_layers(const HeifTyped& h,std::uint32_t id,std::span<const std::uint8_t> bytes){
    const auto* master=h.graph.items.find(id);
    if(!master||!master->located)bad("HEIF alpha master missing");
    if(auxiliary(h,id))defer("HEIF auxiliary image selected as master");
    std::uint32_t alpha=0,gain=0;
    bool gain_grid=false;
    for(const auto& r:h.graph.references){
        if(r.type==prem&&(r.from==id||has(r,id)))defer("HEIF premultiplied alpha pending");
        if(r.type!=auxl)continue;
        if(r.from==id)bad("HEIF master has outgoing auxl");
        if(!has(r,id))continue;
        if(r.to.size()!=1)defer("HEIF shared/duplicate auxiliary targets pending");
        const auto* item=h.graph.items.find(r.from);
        if(!item||!item->located)bad("HEIF alpha source missing");
        const auto* aux=auxiliary(h,r.from);
        if(!aux)bad("HEIF auxiliary missing auxC");
        if(aux->type=="urn:com:apple:photo:2020:aux:hdrgainmap"&&!aux->subtype.size){
            if(gain||!item->total_size)defer("HEIF unsupported gain map layout");
            if(item->type==grid){gain=r.from;gain_grid=true;continue;}
            if(item->type!=hvc1)defer("HEIF unsupported gain map type");
            const HevcConfig* config=nullptr;const HeifSpatial* size=nullptr;
            for(const auto& assoc:h.graph.associations)if(assoc.item_id==r.from&&assoc.property_index){
                const auto& prop=h.values[assoc.property_index-1];
                if(auto c=std::get_if<HevcConfig>(&prop)){
                    if(config)bad("Duplicate gain map codec");
                    config=c;
                }else if(auto s=std::get_if<HeifSpatial>(&prop)){
                    if(size)bad("Duplicate gain map size");
                    size=s;
                }else if(assoc.essential&&!std::holds_alternative<HeifAux>(prop)&&
                         !std::holds_alternative<HeifRotation>(prop)&&!std::holds_alternative<HeifPixelInfo>(prop))
                    defer("HEIF gain map essential property");
            }
            if(!size||!size->width||!size->height||!config||config->chroma_format!=0||
               (config->luma_depth!=8&&config->luma_depth!=10))defer("HEIF gain map format");
            gain=r.from;
            continue;
        }
        if(!alpha_type(*aux)||aux->subtype.size)defer("HEIF unsupported auxiliary type/subtype");
        if(alpha)bad("HEIF multiple alpha references");
        if(item->type!=hvc1&&item->type!=grid)defer("HEIF opacity item type");
        alpha=r.from;
    }
    if(alpha)for(const auto& r:h.graph.references){
        if(r.type==prem&&(r.from==alpha||has(r,alpha)))defer("HEIF premultiplied alpha pending");
        if(r.type==auxl&&(has(r,alpha)||(r.from==alpha&&r.to!=std::vector<std::uint32_t>{id})))
            bad("HEIF alpha chain/cycle");
        if(r.type==dimg&&has(r,alpha))defer("HEIF alpha used as derived tile");
    }
    std::uint32_t tone=0;
    if(gain)for(const auto& r:h.graph.references){
        if(gain_grid&&r.type==dimg&&r.from==gain)continue;
        if(r.type==auxl&&r.from==gain&&r.to.size()==1&&r.to.front()==id)continue;
        if(metadata_edge(h,r,gain))continue;
        if(!tone&&r.type==dimg&&r.to.size()==2&&r.to[0]==id&&r.to[1]==gain&&
           r.from!=id&&r.from!=gain&&r.from!=alpha){
            const auto* item=h.graph.items.find(r.from);
            if(item&&item->type==fourcc('t','m','a','p')&&item->located&&item->total_size&&!auxiliary(h,r.from)){
                tone=r.from;
                continue;
            }
        }
        if(r.from==gain||has(r,gain))defer("HEIF shared gain map dependency");
    }
    if(tone)for(const auto& r:h.graph.references){
        // Reject additional inputs, cycles or other consumers of the tmap.
        if(r.from==tone&&r.type==dimg&&has(r,gain))continue;
        if(metadata_edge(h,r,tone))continue;
        if(r.from==tone||has(r,tone))defer("HEIF shared tone map dependency");
    }
    const Layers layers{alpha,gain,tone};
    if(gain_grid)validate_gain_grid(bytes,h,id,layers);
    return layers;
}
}
std::uint32_t select_heif_alpha(const HeifTyped& h,std::uint32_t id,std::span<const std::uint8_t> bytes){
    return select_layers(h,id,bytes).alpha;
}
void project_heif_sdr(HeifTyped& h,std::uint32_t id,std::span<const std::uint8_t> bytes){
    strip_enhancement(h,select_layers(h,id,bytes));
}
Image decode_heif_image(std::span<const std::uint8_t> bytes,const HeifTyped& h,std::uint32_t id,unsigned workers){
    const auto layers=select_layers(h,id,bytes);
    const auto alpha=layers.alpha;
    if(!alpha&&!layers.gain){
        const auto* item=h.graph.items.find(id);
        if(item->type==hvc1)return decode_heif_direct(bytes,h,id,workers);
        if(item->type==grid)return decode_heif_grid(bytes,h,id,workers);
        defer("HEIF primary item type");
    }
    // Project only the validated opacity and optional Apple enhancement edges.
    // Existing direct/grid validators still inspect all tile dependencies.
    // No input bytes are modified, and no unknown aux or prem edge is dropped.
    auto projected=h;
    strip_enhancement(projected,layers);
    if(alpha)std::erase_if(projected.graph.references,[&](const auto& r){
        return r.type==auxl&&r.from==alpha&&r.to.size()==1&&r.to.front()==id;
    });
    if(!alpha){
        const auto* item=projected.graph.items.find(id);
        if(item->type==hvc1)return decode_heif_direct(bytes,projected,id,workers);
        if(item->type==grid)return decode_heif_grid(bytes,projected,id,workers);
        defer("HEIF primary item type");
    }
    std::erase_if(projected.graph.associations,[&](const auto& a){
        return a.item_id==alpha&&a.property_index&&
            std::holds_alternative<HeifAux>(projected.values[a.property_index-1]);
    });
    // Check metadata geometry before allocating decoded layers.
    const auto* m=projected.graph.items.find(id);const auto* a=projected.graph.items.find(alpha);
    auto mp=select_heif_image_properties(projected,id,m->type==grid);
    auto ap=select_heif_image_properties(projected,alpha,a->type==grid);
    if(ap.icc)defer("HEIF alpha ICC");
    if(!ap.transforms.empty())defer("HEIF opacity-local transforms pending");
    if(mp.spatial->width!=ap.spatial->width||mp.spatial->height!=ap.spatial->height)
        defer("HEIF alpha geometry mismatch");
    auto main=layer(bytes,projected,id,false,workers);
    auto im=hevc_to_bgra(main.samples,main.color,workers);
    heif_icc_to_srgb(im,bytes,main.props.icc,workers);
    // Release color YUV before decoding auxiliary pixels.
    main.samples={};
    auto opacity=layer(bytes,projected,alpha,true,workers);
    const auto& p=opacity.samples.planes[0];
    if(opacity.samples.chroma!=0)defer("HEIF opacity must be monochrome");
    heif_apply_alpha(im,p.samples,p.width,p.height,opacity.samples.bit_depth);
    opacity.samples={};
    return apply_heif_transforms(std::move(im),main.props);
}
Image decode_heif_image_primary(std::span<const std::uint8_t> bytes){
    auto h=parse_heif_typed(bytes);
    return decode_heif_image(bytes,h,h.graph.items.primary_id,6);
}
}
