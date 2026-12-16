#include "avif_raster.hpp"
#include "avif_transform.hpp"
#include "av1_color.hpp"
#include <algorithm>
#include <map>
#include <set>
#include <string_view>
#include <utility>

namespace cpv {
namespace {
using Bytes=std::span<const std::uint8_t>;
constexpr std::uint64_t byte_budget=256ULL*1024*1024;
constexpr std::uint64_t metadata_budget=16ULL*1024*1024;
constexpr auto av01=fourcc('a','v','0','1'),grid_type=fourcc('g','r','i','d');
constexpr auto dimg=fourcc('d','i','m','g'),auxl=fourcc('a','u','x','l'),prem=fourcc('p','r','e','m');
constexpr std::string_view alpha_type="urn:mpeg:mpegB:cicp:systems:auxiliary:alpha";
[[noreturn]] void bad(const char* s){throw std::runtime_error(s);}
[[noreturn]] void unsupported(const char* s){throw AvifUnsupported(s);}
void charge(std::uint64_t& used,std::uint64_t amount,std::uint64_t limit,const char* message){
    if(used>limit||amount>limit-used)unsupported(message);
    used+=amount;
}
std::uint64_t rgba_bytes(unsigned width,unsigned height){
    if(!width||!height)bad("AVIF empty image geometry");
    if(width>65536||height>65536||std::uint64_t(width)*height>byte_budget/4)
        unsupported("AVIF image raster budget");
    return std::uint64_t(width)*height*4;
}
void format_context(const Av1Sequence& s){
    if((s.depth!=8&&s.depth!=10&&s.depth!=12)||s.mono>1||s.sx>1||s.sy>s.sx||
       s.chroma_position>2||s.full_range>1)bad("AVIF plane format context");
}
std::uint64_t plane_bytes(unsigned width,unsigned height,const Av1Sequence& s){
    format_context(s);(void)rgba_bytes(width,height);
    const auto luma=std::uint64_t(width)*height;
    const auto chroma=std::uint64_t((width+s.sx)>>s.sx)*((height+s.sy)>>s.sy);
    return 2*(luma+(s.mono?0:2*chroma));
}
void set_color(Av1Sequence& s,const AvifDisplayColor& color){
    s.primaries=color.primaries;s.transfer=color.transfer;s.matrix=color.matrix;s.full_range=color.full_range;
}
bool same_format(const Av1Sequence& a,const Av1Sequence& b){
    return a.depth==b.depth&&a.mono==b.mono&&a.sx==b.sx&&a.sy==b.sy&&
           a.chroma_position==b.chroma_position&&a.primaries==b.primaries&&
           a.transfer==b.transfer&&a.matrix==b.matrix&&a.full_range==b.full_range;
}
void plane_context(const Av1NativeRaster& raster,unsigned width,unsigned height){
    const auto& s=raster.sequence;format_context(s);
    if(raster.grain_pending||raster.plane_count!=(s.mono?1u:3u))bad("AVIF incomplete native planes");
    const unsigned maximum=(1u<<s.depth)-1;
    for(unsigned channel=0;channel<3;++channel){
        const auto& p=raster.planes[channel];
        if(channel>=raster.plane_count){
            if(p.width||p.height||!p.samples.empty())bad("AVIF excess native plane");
            continue;
        }
        const auto sx=channel?s.sx:0,sy=channel?s.sy:0;
        if(p.width!=((width+sx)>>sx)||p.height!=((height+sy)>>sy)||
           p.samples.size()!=std::size_t(p.width)*p.height||
           std::any_of(p.samples.begin(),p.samples.end(),[&](auto sample){return sample>maximum;}))
            bad("AVIF native plane geometry/range");
    }
}
void grid_geometry(const HeifGrid& g,unsigned tile_width,unsigned tile_height,const Av1Sequence& s){
    (void)rgba_bytes(g.width,g.height);
    if(!g.rows||!g.columns||g.rows>256||g.columns>256||!tile_width||!tile_height)
        bad("AVIF grid geometry");
    const auto count=std::uint64_t(g.rows)*g.columns;
    if(count>4096)unsupported("AVIF grid tile count budget");
    if(g.width>30000||g.height>30000)unsupported("AVIF grid axis budget");
    if(std::uint64_t(tile_width)*(g.columns-1)>=g.width||std::uint64_t(tile_width)*g.columns<g.width||
       std::uint64_t(tile_height)*(g.rows-1)>=g.height||std::uint64_t(tile_height)*g.rows<g.height)
        bad("AVIF grid edge coverage");
    const auto tile_bytes=plane_bytes(tile_width,tile_height,s);
    if(tile_bytes>byte_budget/count||plane_bytes(g.width,g.height,s)>byte_budget)
        unsupported("AVIF grid plane work budget");
    if(!s.mono&&((g.columns>1&&s.sx&&(tile_width&1))||(g.rows>1&&s.sy&&(tile_height&1))))
        unsupported("AVIF grid interior chroma alignment");
}
bool targets(const HeifReference& ref,std::uint32_t id){
    return std::find(ref.to.begin(),ref.to.end(),id)!=ref.to.end();
}
bool deferred_property(FourCC type){
    switch(type){
    case fourcc('a','1','o','p'):case fourcc('l','s','e','l'):case fourcc('a','1','l','x'):
    case fourcc('c','l','l','i'):case fourcc('m','d','c','v'):case fourcc('c','c','l','v'):
    case fourcc('a','m','v','e'):case fourcc('r','e','v','e'):case fourcc('n','d','w','t'):
    case fourcc('r','l','o','c'):case fourcc('h','v','c','C'):case fourcc('u','n','c','C'):
        return true;
    default:return false;
    }
}
struct Properties {
    std::uint32_t width{},height{};
    std::vector<std::uint8_t> depths;
    std::vector<HeifColor> colors;
    std::vector<HeifValue> transforms;
    std::optional<HeifAux> auxiliary;
};
struct Context {
    Bytes bytes;
    BmffFile file;
    HeifProperties graph;
    std::uint64_t metadata_work{},coded_work{},plane_work{};
    void metadata(){
        charge(metadata_work,std::uint64_t(graph.associations.size())+file.top.size()+file.meta_children.size()+1,
               metadata_budget,"AVIF graph metadata work budget");
    }
};
Properties select_properties(Context& c,std::uint32_t id,bool opacity,bool grid){
    c.metadata();Properties out;
    const auto* item=c.graph.items.find(id);
    if(!item||!item->located)bad("AVIF selected item missing/location");
    if(item->type!=(grid?grid_type:av01))unsupported("AVIF selected image item type");
    bool spatial=false,pixi=false,config=false;
    std::set<std::uint16_t> seen;
    std::set<FourCC> colors,transforms;
    for(const auto& association:c.graph.associations){
        if(association.item_id!=id)continue;
        if(!association.property_index){if(association.essential)bad("AVIF essential zero property");continue;}
        if(association.property_index>c.graph.properties.size()||!seen.insert(association.property_index).second)
            bad("AVIF selected property index/duplicate");
        const auto& box=c.graph.properties[association.property_index-1];
        if(box.type==fourcc('a','v','1','C')){
            if(config||grid)bad("AVIF invalid selected av1C");
            config=true;continue;
        }
        if(deferred_property(box.type))unsupported("AVIF selected presentation/layer property deferred");
        if(box.type==fourcc('i','s','p','e')||box.type==fourcc('p','i','x','i')||box.type==fourcc('c','o','l','r')||
           box.type==fourcc('a','u','x','C')||box.type==fourcc('p','a','s','p')||box.type==fourcc('c','l','a','p')||
           box.type==fourcc('i','r','o','t')||box.type==fourcc('i','m','i','r')){
            auto value=parse_heif_property(c.bytes,box);
            if(const auto* p=std::get_if<HeifSpatial>(&value)){
                if(spatial)bad("AVIF duplicate selected ispe");
                spatial=true;out.width=p->width;out.height=p->height;
            }else if(const auto* p=std::get_if<HeifPixelInfo>(&value)){
                if(pixi)bad("AVIF duplicate selected pixi");
                pixi=true;out.depths=p->depths;
            }else if(const auto* p=std::get_if<HeifColor>(&value)){
                if(!colors.insert(p->type).second)bad("AVIF duplicate selected color type");
                out.colors.push_back(*p);
            }else if(const auto* p=std::get_if<HeifAux>(&value)){
                if(out.auxiliary)bad("AVIF duplicate selected auxC");
                if(!opacity)unsupported("AVIF auxiliary selected as color image");
                if(p->type!=alpha_type||p->subtype.size)unsupported("AVIF auxiliary type/subtype deferred");
                out.auxiliary=*p;
            }else{
                if(!transforms.insert(box.type).second)bad("AVIF duplicate selected transform");
                out.transforms.push_back(std::move(value));
            }
        }else if(association.essential)unsupported("AVIF unknown selected essential property");
    }
    if(!spatial||(!grid&&!config))bad("AVIF selected ispe/av1C required");
    (void)rgba_bytes(out.width,out.height);
    return out;
}
bool geometric(const Properties& props){
    return std::any_of(props.transforms.begin(),props.transforms.end(),[](const auto& value){
        return !std::holds_alternative<HeifAspect>(value);
    });
}
void check_pixi(const Properties& props,const Av1Sequence& sequence){
    if(!props.depths.empty()&&(props.depths.size()!=(sequence.mono?1u:3u)||
       !std::all_of(props.depths.begin(),props.depths.end(),[&](auto depth){return depth==sequence.depth;})))
        bad("AVIF derived pixi format disagreement");
}
HeifSpatial primary_transform_geometry(const Properties& props){
    unsigned previous=0;
    for(const auto& value:props.transforms){
        const unsigned order=std::holds_alternative<HeifAperture>(value)?1u:
                             std::holds_alternative<HeifRotation>(value)?2u:
                             std::holds_alternative<HeifMirror>(value)?3u:0u;
        if(order&&order<previous)unsupported("AVIF noncanonical transform order");
        if(order)previous=order;
    }
    const auto output=validate_avif_transforms(props.width,props.height,props.transforms);
    for(const auto& value:props.transforms)if(const auto* aperture=std::get_if<HeifAperture>(&value)){
        // AVIF 1.2 requires a top-left crop unless an uncropped non-hidden
        // secondary image is available. The secondary exception is deferred.
        // Pure transform validation above proved nonzero integral denominators
        // and in-bounds extents before this arithmetic.
        const auto width=aperture->width_n/aperture->width_d;
        const auto height=aperture->height_n/aperture->height_d;
        const auto x=std::int64_t(props.width-width)*aperture->horizontal_d+2*std::int64_t(aperture->horizontal_n);
        const auto y=std::int64_t(props.height-height)*aperture->vertical_d+2*std::int64_t(aperture->vertical_n);
        if(x||y)unsupported("AVIF nonzero clap origin secondary exception deferred");
    }
    return output;
}
HeifGrid read_grid(Context& c,const HeifItem& item){
    if(item.total_size!=8&&item.total_size!=12)bad("AVIF grid payload size");
    std::vector<std::uint8_t> payload;payload.reserve(item.total_size);
    for(const auto& extent:item.extents){
        if(extent.offset>c.bytes.size()||extent.size>c.bytes.size()-extent.offset||
           extent.size>item.total_size-payload.size())bad("AVIF grid extent bounds");
        if(item.method==0){
            const bool inside=std::any_of(c.file.top.begin(),c.file.top.end(),[&](const auto& box){
                return box.type==fourcc('m','d','a','t')&&extent.offset>=box.payload_offset&&
                       extent.offset-box.payload_offset<=box.payload_size&&
                       extent.size<=box.payload_size-(extent.offset-box.payload_offset);
            });
            if(!inside)unsupported("AVIF grid extent outside mdat");
        }else if(item.method!=1)unsupported("AVIF grid extent construction deferred");
        const auto part=c.bytes.subspan(extent.offset,extent.size);payload.insert(payload.end(),part.begin(),part.end());
    }
    if(payload.size()!=item.total_size)bad("AVIF grid extent total");
    if(payload.size()>=4&&std::uint64_t(unsigned(payload[2])+1)*(unsigned(payload[3])+1)>4096)
        unsupported("AVIF grid tile count budget");
    return parse_heif_grid(payload);
}
struct CodedItem {
    AvifPrimary item;
    AvifDirectHeaders headers;
    AvifDisplayColor color;
};
struct Layer {
    std::uint32_t id{};
    bool opacity{},grid{};
    Properties props;
    HeifGrid layout;
    std::vector<std::uint32_t> tiles;
    std::map<std::uint32_t,CodedItem> coded;
    Av1Sequence format;
    AvifDisplayColor color;
};
Layer select_layer(Context& c,std::uint32_t id,bool opacity){
    const auto* item=c.graph.items.find(id);
    if(!item||!item->located)bad("AVIF layer missing/location");
    if(item->type!=av01&&item->type!=grid_type)unsupported("AVIF derived item type deferred");
    Layer layer;layer.id=id;layer.opacity=opacity;layer.grid=item->type==grid_type;
    layer.props=select_properties(c,id,opacity,layer.grid);
    if(opacity&&!layer.props.auxiliary)bad("AVIF alpha layer missing auxC");
    if(opacity&&geometric(layer.props))unsupported("AVIF alpha-local transforms deferred");
    if(opacity)(void)validate_avif_transforms(layer.props.width,layer.props.height,layer.props.transforms);
    if(layer.grid){
        layer.layout=read_grid(c,*item);
        if(layer.props.width!=layer.layout.width||layer.props.height!=layer.layout.height)
            bad("AVIF grid ispe disagreement");
        const HeifReference* relation=nullptr;
        for(const auto& ref:c.graph.references)if(ref.type==dimg&&ref.from==id){
            if(relation)bad("AVIF duplicate grid dimg");
            relation=&ref;
        }
        if(!relation||relation->to.size()!=std::size_t(layer.layout.rows)*layer.layout.columns)
            bad("AVIF grid dimg count");
        layer.tiles=relation->to;
    }else layer.tiles={id};
    unsigned width=0,height=0;
    for(const auto tile:layer.tiles){
        if(layer.grid&&tile==id)bad("AVIF grid self cycle");
        const auto* coded_item=c.graph.items.find(tile);
        if(!coded_item||!coded_item->located)bad("AVIF grid tile missing/location");
        if(coded_item->type!=av01)unsupported("AVIF nested/non-av01 grid tile deferred");
        if(!layer.coded.contains(tile)){
            auto props=layer.grid?select_properties(c,tile,opacity,false):layer.props;
            if(layer.grid&&geometric(props))unsupported("AVIF grid tile-local transforms deferred");
            if(layer.grid)(void)validate_avif_transforms(props.width,props.height,props.transforms);
            c.metadata();
            CodedItem coded;coded.item=parse_avif_item(c.bytes,c.graph,tile,opacity);
            coded.headers=inspect_avif_item(coded.item);
            auto format=coded.headers.sequence;
            if(opacity){
                if(!format.mono||!format.full_range)bad("AVIF alpha requires monochrome full-range AV1");
                // AVIF 4.1: alpha colr is ignored, regardless of its CICP or
                // ICC type. Decode/grain still use the original AV1 context.
                coded.color={2,2,2,1};
            }else{
                coded.color=resolve_avif_direct_color(coded.item,format);
                if(layer.grid&&!layer.props.colors.empty()){
                    set_color(format,coded.color);
                    AvifPrimary parent;parent.colors=layer.props.colors;
                    coded.color=resolve_avif_direct_color(parent,format);
                }
            }
            set_color(format,coded.color);
            if(layer.coded.empty()){
                width=coded.item.width;height=coded.item.height;
                layer.format=format;layer.color=coded.color;
            }else{
                if(width!=coded.item.width||height!=coded.item.height)bad("AVIF unequal grid tile geometry");
                if(!same_format(format,layer.format)||format.profile!=layer.format.profile)
                    unsupported("AVIF mixed grid tile format/color");
            }
            layer.coded.emplace(tile,std::move(coded));
        }
        const auto& coded=layer.coded.at(tile);
        charge(c.coded_work,coded.item.data.size(),byte_budget,"AVIF aggregate coded decode work budget");
        charge(c.plane_work,plane_bytes(coded.item.width,coded.item.height,coded.headers.sequence),byte_budget,
               "AVIF aggregate native plane work budget");
    }
    check_pixi(layer.props,layer.format);
    if(layer.grid){
        grid_geometry(layer.layout,width,height,layer.format);
        // MIAF grid inputs are at least 64x64. The supported subsampled
        // container subset also requires complete chroma sample geometry on
        // both tile and output edges (420: both axes; 422: horizontal).
        if(width<64||height<64)unsupported("AVIF grid tile minimum dimensions");
        if(!layer.format.mono&&((layer.format.sx&&((width|layer.layout.width)&1))||
           (layer.format.sy&&((height|layer.layout.height)&1))))
            unsupported("AVIF grid chroma-aligned output/tile dimensions");
    }
    return layer;
}
std::uint32_t alpha_id(const HeifProperties& graph,std::uint32_t master){
    std::uint32_t alpha=0;
    for(const auto& ref:graph.references)if(ref.type==auxl){
        if(ref.from==master)bad("AVIF primary outgoing auxiliary relation");
        if(!targets(ref,master))continue;
        if(ref.to.size()!=1)unsupported("AVIF shared auxiliary targets deferred");
        if(alpha)bad("AVIF duplicate alpha relation");
        if(ref.from==master)bad("AVIF alpha self cycle");
        alpha=ref.from;
    }
    return alpha;
}
void validate_relations(const Context& c,const Layer& color,const std::optional<Layer>& alpha,
                        std::uint32_t thumbnail_master=0){
    std::set<std::uint32_t> selected{color.id};
    for(const auto& [id,item]:color.coded){(void)item;selected.insert(id);}
    if(alpha){
        if(selected.contains(alpha->id))bad("AVIF alpha/color graph cycle");
        selected.insert(alpha->id);
        for(const auto& [id,item]:alpha->coded){
            (void)item;
            if(id!=alpha->id&&!selected.insert(id).second)bad("AVIF alpha/color shared coded dependency");
            if(color.coded.contains(id)||id==color.id)bad("AVIF alpha/color shared coded dependency");
        }
    }
    for(const auto& ref:c.graph.references){
        bool touches=selected.contains(ref.from);
        if(!touches)for(const auto target:ref.to)if(selected.contains(target)){touches=true;break;}
        if(!touches)continue;
        if(ref.type==prem)unsupported("AVIF premultiplied alpha deferred");
        if(ref.type==auxl){
            if(alpha&&ref.from==alpha->id&&ref.to==std::vector<std::uint32_t>{color.id})continue;
            bad("AVIF auxiliary chain/cycle");
        }
        if(ref.type==dimg){
            if(color.grid&&ref.from==color.id&&ref.to==color.tiles)continue;
            if(alpha&&alpha->grid&&ref.from==alpha->id&&ref.to==alpha->tiles)continue;
            if(color.coded.contains(ref.from)||(alpha&&alpha->coded.contains(ref.from)))
                bad("AVIF coded item derived relation/cycle");
            unsupported("AVIF selected tile shared with another derived graph");
        }
        const auto* source=c.graph.items.find(ref.from);
        if(ref.type==fourcc('c','d','s','c')&&!selected.contains(ref.from)&&source&&
           (source->type==fourcc('E','x','i','f')||source->type==fourcc('m','i','m','e')))continue;
        if(thumbnail_master&&ref.type==fourcc('t','h','m','b')&&ref.from==color.id&&
           ref.to==std::vector<std::uint32_t>{thumbnail_master})continue;
        // Thumbnails describe another view but never change primary pixels.
        // Only an incoming, external single-target thumbnail edge is ignored.
        if(!thumbnail_master&&ref.type==fourcc('t','h','m','b')&&!selected.contains(ref.from)&&source&&
           (source->type==av01||source->type==grid_type)&&ref.to==std::vector<std::uint32_t>{color.id})continue;
        unsupported("AVIF selected item reference deferred");
    }
}
struct Plan {
    Layer color;
    std::optional<Layer> alpha;
    AvifImageInfo info;
};
Plan plan(Bytes bytes,std::uint32_t selected=0){
    Context c{bytes,parse_bmff(bytes),parse_heif_properties(bytes)};
    if(!c.file.av1_brand||c.file.sequence_brand||c.file.top.empty()||
       c.file.top.front().type!=fourcc('f','t','y','p'))unsupported("AVIF still brand/first ftyp required");
    for(const auto& box:c.file.top)
        if(box.type==fourcc('m','o','o','v')||box.type==fourcc('m','o','o','f'))
            unsupported("AVIF image sequence presentation deferred");
    for(const auto& box:c.file.meta_children)
        if(box.type==fourcc('g','r','p','l'))unsupported("AVIF alternate presentation groups deferred");
    const auto primary=c.graph.items.primary_id;
    // The shared item parser also enforces this. Keep the presentation
    // boundary explicit because coded-item parsing deliberately admits hidden
    // grid tiles and auxiliary images.
    const auto* primary_item=c.graph.items.find(primary);
    if(!primary_item||!primary_item->located||primary_item->hidden)bad("AVIF primary image unavailable");
    if(!selected)selected=primary;
    if(selected!=primary){
        if(primary_item->type!=av01&&primary_item->type!=grid_type)
            unsupported("AVIF thumbnail primary image type deferred");
        const auto* item=c.graph.items.find(selected);
        if(!item||!item->located||item->type!=av01)unsupported("AVIF selected thumbnail must be a direct av01 item");
        unsigned links=0;
        for(const auto& ref:c.graph.references)if(ref.type==fourcc('t','h','m','b')&&ref.from==selected){
            if(ref.to!=std::vector<std::uint32_t>{primary})bad("AVIF thumbnail must reference the real primary only");
            ++links;
        }
        if(links!=1)bad("AVIF thumbnail requires one primary relation");
    }
    const auto alpha=alpha_id(c.graph,selected);
    Plan p;p.color=select_layer(c,selected,false);
    const auto output=primary_transform_geometry(p.color.props);
    if(alpha){
        p.alpha=select_layer(c,alpha,true);
        if(p.alpha->props.width!=p.color.props.width||p.alpha->props.height!=p.color.props.height)
            bad("AVIF alpha image geometry disagreement");
        if(p.alpha->format.depth!=p.color.format.depth)bad("AVIF alpha/master bit depth disagreement");
    }
    validate_relations(c,p.color,p.alpha,selected==primary?0:primary);
    const auto& s=p.color.format;
    p.info.primary_id=primary;p.info.width=p.color.props.width;p.info.height=p.color.props.height;
    p.info.output_width=output.width;p.info.output_height=output.height;p.info.alpha_id=alpha;
    p.info.depth=s.depth;p.info.mono=s.mono;p.info.sx=s.sx;p.info.sy=s.sy;
    p.info.chroma_position=s.chroma_position;p.info.profile=s.profile;p.info.color=p.color.color;
    p.info.alpha=alpha!=0;p.info.transforms=p.color.props.transforms;
    p.info.color_tiles=static_cast<unsigned>(p.color.tiles.size());
    if(p.color.grid){p.info.grid_rows=p.color.layout.rows;p.info.grid_columns=p.color.layout.columns;}
    if(p.alpha)p.info.alpha_tiles=static_cast<unsigned>(p.alpha->tiles.size());
    auto account=[&](const Layer& layer){
        const auto pixels=std::uint64_t(layer.props.width)*layer.props.height;
        p.info.decode_work_pixels+=pixels;
        p.info.max_decoded_item_pixels=std::max(p.info.max_decoded_item_pixels,pixels);
        if(layer.grid)for(const auto id:layer.tiles){
            const auto& item=layer.coded.at(id).item;
            const auto tile=std::uint64_t(item.width)*item.height;
            p.info.decode_work_pixels+=tile;
            p.info.max_decoded_item_pixels=std::max(p.info.max_decoded_item_pixels,tile);
        }
    };
    account(p.color);if(p.alpha)account(*p.alpha);
    return p;
}
Av1NativeRaster decode_layer(const Layer& layer){
    if(!layer.grid){
        const auto& coded=layer.coded.at(layer.id);
        auto raster=decode_avif_item_raster(coded.item);
        set_color(raster.sequence,coded.color);return raster;
    }
    const auto& first=layer.coded.at(layer.tiles.front());
    AvifGridAssembler assembler(layer.layout,first.item.width,first.item.height,layer.format);
    for(const auto id:layer.tiles){
        const auto& coded=layer.coded.at(id);
        auto raster=decode_avif_item_raster(coded.item);
        set_color(raster.sequence,coded.color);assembler.add(raster);
    }
    return assembler.finish();
}
Image render(const Plan& p){
    // Do not retain native color planes while decoding the independent alpha
    // layer. Grid tiles are also consumed one at a time by the assembler.
    auto image=av1_to_bgra(decode_layer(p.color));
    if(p.alpha){
        auto alpha=decode_layer(*p.alpha);
        if(!alpha.sequence.mono||!alpha.sequence.full_range||alpha.plane_count!=1)
            bad("AVIF invalid decoded alpha format");
        const auto& plane=alpha.planes[0];
        apply_avif_alpha(image,plane.samples,plane.width,plane.height,alpha.sequence.depth);
    }
    return apply_avif_transforms(std::move(image),p.color.props.transforms);
}
} // namespace

AvifGridAssembler::AvifGridAssembler(const HeifGrid& grid,unsigned tile_width,unsigned tile_height,
                                   const Av1Sequence& sequence)
    :grid_(grid),tile_width_(tile_width),tile_height_(tile_height){
    grid_geometry(grid,tile_width,tile_height,sequence);
    raster_.sequence=sequence;raster_.plane_count=sequence.mono?1u:3u;
    raster_.frame.width=raster_.frame.upscaled_width=raster_.frame.render_width=grid.width;
    raster_.frame.height=raster_.frame.render_height=grid.height;
    for(unsigned channel=0;channel<raster_.plane_count;++channel){
        auto& p=raster_.planes[channel];const auto sx=channel?sequence.sx:0,sy=channel?sequence.sy:0;
        p.width=(grid.width+sx)>>sx;p.height=(grid.height+sy)>>sy;
        p.samples.resize(std::size_t(p.width)*p.height);
    }
}
void AvifGridAssembler::add(const Av1NativeRaster& tile){
    if(finished_||next_>=std::size_t(grid_.rows)*grid_.columns)bad("AVIF grid excess/finished tile");
    if(!same_format(tile.sequence,raster_.sequence))unsupported("AVIF grid tile format disagreement");
    plane_context(tile,tile_width_,tile_height_);
    for(unsigned channel=0;channel<raster_.plane_count;++channel){
        auto& dst=raster_.planes[channel];const auto& src=tile.planes[channel];
        const auto sx=channel?raster_.sequence.sx:0,sy=channel?raster_.sequence.sy:0;
        const auto x=(unsigned(next_%grid_.columns)*tile_width_)>>sx;
        const auto y=(unsigned(next_/grid_.columns)*tile_height_)>>sy;
        if(x>=dst.width||y>=dst.height)bad("AVIF grid plane placement");
        const auto width=std::min(src.width,dst.width-x),height=std::min(src.height,dst.height-y);
        for(unsigned row=0;row<height;++row)
            std::copy_n(src.samples.data()+std::size_t(row)*src.width,width,
                        dst.samples.data()+std::size_t(y+row)*dst.width+x);
    }
    ++next_;
}
Av1NativeRaster AvifGridAssembler::finish(){
    if(finished_||next_!=std::size_t(grid_.rows)*grid_.columns)bad("AVIF grid incomplete/finished assembly");
    finished_=true;return std::move(raster_);
}
void apply_avif_alpha(Image& image,std::span<const std::uint16_t> samples,unsigned width,unsigned height,unsigned depth){
    if(width!=image.width||height!=image.height||image.pixels.size()!=rgba_bytes(width,height)||
       samples.size()!=std::size_t(width)*height||(depth!=8&&depth!=10&&depth!=12))
        bad("AVIF alpha raster geometry/depth");
    const unsigned maximum=(1u<<depth)-1;
    if(std::any_of(samples.begin(),samples.end(),[&](auto value){return value>maximum;}))bad("AVIF alpha sample range");
    for(std::size_t i=0;i<samples.size();++i)
        image.pixels[4*i+3]=static_cast<std::uint8_t>((unsigned(samples[i])*255+maximum/2)/maximum);
}
AvifImageInfo inspect_avif_image(Bytes bytes){return plan(bytes).info;}
Image decode_avif_image_primary(Bytes bytes){
    return render(plan(bytes));
}
AvifImageInfo inspect_avif_image_item(Bytes bytes,std::uint32_t item_id){
    if(!item_id)bad("AVIF selected item ID is zero");
    return plan(bytes,item_id).info;
}
Image decode_avif_image_item(Bytes bytes,std::uint32_t item_id){
    if(!item_id)bad("AVIF selected item ID is zero");
    return render(plan(bytes,item_id));
}
} // namespace cpv
