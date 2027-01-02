#include "extra_formats.hpp"
#include "scene.hpp"
#include "tiff.hpp"
#include "j2k.hpp"
#include "professional.hpp"
#include "dng.hpp"
#include "cr2.hpp"
#include "camera_raw.hpp"
#include "jxl.hpp"
#include "image_properties.hpp"
#include "tiff_metadata.hpp"
#include "container_metadata.hpp"
#include "image_decode.hpp"
#include "apng.hpp"
#include "webp_container.hpp"
#include "heif_alpha.hpp"
#include "vvc.hpp"
#include "avif_raster.hpp"
#include "hevc_sps.hpp"
#include "format_metadata.hpp"
#include <algorithm>
#include <cstring>
#include <iomanip>
#include <locale>
#include <numeric>
#include <sstream>
#include <stdexcept>
#include <utility>
namespace cpv {
namespace {
using F=PropertyField;using G=PropertyGroup;using B=std::span<const std::uint8_t>;
struct FieldSpec {const char* label;G group;};
constexpr FieldSpec specs[]{
    {"File name",G::file},
    {"File size",G::file},
    {"Exact bytes",G::file},
    {"Format",G::file},
    {"Codec",G::file},
    {"Full path",G::file},
    {"Extension",G::file},
    {"Resolution",G::image},
    {"Megapixels",G::image},
    {"Aspect ratio",G::image},
    {"Bit depth",G::image},
    {"Color model",G::image},
    {"Chroma subsampling",G::image},
    {"Compression",G::image},
    {"Alpha",G::image},
    {"Color profile",G::image},
    {"Channels",G::image},
    {"Stored bits per pixel",G::image},
    {"Source resolution",G::image},
    {"DPI",G::image},
    {"Orientation",G::image},
    {"Scan mode",G::image},
    {"Frames",G::image},
    {"Duration",G::image},
    {"Loop count",G::image},
    {"Pages",G::image},
    {"Primary item",G::image},
    {"Grid",G::image},
    {"Codec profile",G::image},
    {"Color range",G::image},
    {"Color matrix",G::image},
    {"Gamma",G::image},
    {"Color primaries",G::image},
    {"Transfer characteristics",G::image},
    {"Coded resolution",G::image},
    {"Visible resolution",G::image},
    {"Chroma location",G::image},
    {"Software",G::image},
    {"Copyright",G::image},
    {"File created",G::image},
    {"File modified",G::image},
    {"Metadata modified",G::image},
    {"Manufacturer",G::camera},
    {"Model",G::camera},
    {"ISO",G::camera},
    {"Exposure time",G::camera},
    {"Aperture",G::camera},
    {"Focal length",G::camera},
    {"Lens manufacturer",G::camera},
    {"Lens model",G::camera},
    {"Exposure compensation",G::camera},
    {"Flash",G::camera},
    {"White balance",G::camera},
    {"Body serial number",G::camera},
    {"Firmware version",G::camera},
    {"Lens serial number",G::camera},
    {"Camera owner",G::camera},
    {"Artist",G::camera},
    {"Lens specification",G::camera},
    {"35 mm equivalent",G::camera},
    {"Exposure program",G::camera},
    {"Exposure mode",G::camera},
    {"Metering mode",G::camera},
    {"Brightness",G::camera},
    {"Maximum aperture",G::camera},
    {"Subject distance",G::camera},
    {"Light source",G::camera},
    {"Scene capture type",G::camera},
    {"Digital zoom",G::camera},
    {"Contrast",G::camera},
    {"Saturation",G::camera},
    {"Sharpness",G::camera},
    {"Sensing method",G::camera},
    {"EXIF version",G::camera},
    {"Flash mode",G::camera},
    {"Flash return detection",G::camera},
    {"Flash function",G::camera},
    {"Red-eye reduction",G::camera},
    {"Flash energy",G::camera},
    {"Exposure index",G::camera},
    {"Focal plane resolution",G::camera},
    {"Subject distance range",G::camera},
    {"Gain control",G::camera},
    {"Custom rendering",G::camera},
    {"File source",G::camera},
    {"Scene type",G::camera},
    {"Interoperability index",G::camera},
    {"Interoperability version",G::camera},
    {"GPS latitude",G::camera},
    {"GPS longitude",G::camera},
    {"GPS altitude",G::camera},
    {"GPS camera direction",G::camera},
    {"GPS travel direction",G::camera},
    {"GPS speed",G::camera},
    {"GPS horizontal positioning error",G::camera},
    {"GPS map datum",G::camera},
    {"GPS status",G::camera},
    {"GPS measurement mode",G::camera},
    {"GPS dilution of precision",G::camera},
    {"Capture date",G::camera},
    {"Digitized date",G::camera},
    {"GPS date and time",G::camera}
};
static_assert(std::size(specs)==static_cast<unsigned>(F::count));
constexpr const char* groups[]{"File information","Image information","Camera information"};
std::string decimal(long double n,int precision=2){
    std::ostringstream s;s.imbue(std::locale::classic());s<<std::fixed<<std::setprecision(precision)<<n;
    auto t=s.str();if(t.find('.')!=std::string::npos){while(t.back()=='0')t.pop_back();if(t.back()=='.')t.pop_back();}return t;
}
std::string dims(unsigned w,unsigned h){return std::to_string(w)+" x "+std::to_string(h);}
bool match(B b,std::size_t p,std::string_view tag){
    return p<=b.size()&&tag.size()<=b.size()-p&&std::memcmp(b.data()+p,tag.data(),tag.size())==0;
}
unsigned number(B b,std::size_t p,unsigned n,bool little=false){
    if(p>b.size()||n>b.size()-p||n>4)throw std::runtime_error("property bounds");
    unsigned v=0;for(unsigned i=0;i<n;++i)v=(v<<8)|b[p+(little?n-1-i:i)];return v;
}
void source(ImageProperties& out,unsigned w,unsigned h,unsigned dw,unsigned dh){
    if(w&&h&&(w!=dw||h!=dh))out.add(F::source_resolution,dims(w,h));
}
void basic(ImageProperties& p,F field,unsigned v){p.add(field,std::to_string(v));}
void png(ImageProperties& p,B b,unsigned dw,unsigned dh){
    if(b.size()<33||number(b,8,4)!=13||!match(b,12,"IHDR"))return;
    auto w=number(b,16,4),h=number(b,20,4);unsigned d=b[24],c=b[25];
    if(!w||!h||b[26]||b[27]||b[28]>1)return;
    bool valid=(c==0&&(d==1||d==2||d==4||d==8||d==16))||
        (c==3&&(d==1||d==2||d==4||d==8))||((c==2||c==4||c==6)&&(d==8||d==16));
    if(!valid)return;
    bool animated=has_apng_control(b);
    p.add(F::format,animated?"APNG":"PNG");p.add(F::codec,"DEFLATE");
    source(p,w,h,dw,dh);p.add(F::bit_depth,std::to_string(d)+" bits per sample");
    p.add(F::color_model,c==0||c==4?"Grayscale":c==3?"Indexed":"RGB");
    basic(p,F::channels,c==6?4:c==2?3:c==4?2:1);
    p.add(F::compression,"Lossless");p.add(F::scan,b[28]?"Adam7 interlaced":"Non-interlaced");
    if(c==4||c==6)p.add(F::alpha,"Alpha channel");
    // Optional chunks are handled by inspect_format_metadata.
}
void jpeg(ImageProperties& p,B b,unsigned dw,unsigned dh){
    p.add(F::format,"JPEG");p.add(F::codec,"JPEG");
    std::size_t pos=2;
    for(unsigned count=0;count<65536&&pos<b.size();++count){
        if(b[pos++]!=255)return;
        while(pos<b.size()&&b[pos]==255)++pos;
        if(pos==b.size())return;
        unsigned marker=b[pos++];
        if(marker==0xda||marker==0xd9||marker==0||marker==0xd8)return;
        if(marker==1||(marker>=0xd0&&marker<=0xd7))continue;
        unsigned length=number(b,pos,2);
        if(length<2||length>b.size()-pos)return;
        if(marker==0xc0||marker==0xc1||marker==0xc2){
            if(length<8)return;
            auto d=b[pos+2];auto h=number(b,pos+3,2),w=number(b,pos+5,2);unsigned n=b[pos+7];
            if(!w||!h||d!=8||!(n==1||n==3||n==4)||length!=8+3*n)return;
            source(p,w,h,dw,dh);p.add(F::bit_depth,std::to_string(d)+" bits per sample");
            basic(p,F::channels,n);if(n==1)p.add(F::color_model,"Grayscale");
            p.add(F::compression,"Lossy");
            p.add(F::scan,marker==0xc2?"Progressive":marker==0xc0?"Baseline sequential":"Extended sequential");
            p.add(F::alpha,"None");return;
        }
        pos+=length;
    }
}
void webp(ImageProperties& p,B b,unsigned dw,unsigned dh){
    auto c=parse_webp_for_display(b,true);
    p.add(F::format,"WebP");
    bool lossy=false,lossless=false,alpha=false;
    std::uint64_t duration=0;
    for(const auto& f:c.frames){lossy|=f.codec==WebpCodec::vp8;lossless|=f.codec==WebpCodec::vp8l;alpha|=f.alpha_hint||f.alpha.has_value();duration+=f.duration_ms;}
    p.add(F::codec,lossy&&lossless?"VP8 / VP8L":lossy?"VP8":"VP8L");
    p.add(F::compression,lossy&&lossless?"Mixed":lossy?"Lossy":"Lossless");
    p.add(F::bit_depth,"8 bits per sample");
    p.add(F::color_model,lossy&&lossless?"Mixed":lossy?"YCbCr":"RGB");
    if(lossy&&!lossless)p.add(F::chroma,"4:2:0");
    // VP8L alpha hint is not proof that pixels are non-opaque.
    if(alpha||c.alpha_flag)p.add(F::alpha,"Declared");
    else if(lossy&&!lossless&&!c.animated)p.add(F::alpha,"None");
    if(c.icc&&valid_icc_header(b.subspan(c.icc->offset,c.icc->size)))p.add(F::profile,"ICC profile embedded");
    source(p,c.width,c.height,dw,dh);
    if(c.animated){
        basic(p,F::frame_count,static_cast<unsigned>(c.frames.size()));
        p.add(F::duration,std::to_string(duration)+" ms per play");
        p.add(F::loops,c.loop_count?std::to_string(c.loop_count)+" total plays":"Infinite");
    }
}
void avif(ImageProperties& p,B b,unsigned dw,unsigned dh){
    // Header/graph admission only: no entropy decode and no checksums while
    // preparing the optional Properties model.
    const auto info=inspect_avif_for_display(b);
    p.add(F::format,"AVIF");p.add(F::codec,"AV1");
    basic(p,F::primary_item,info.primary_id);
    if(!parse_bmff(b).sequence_brand)basic(p,F::frame_count,1);
    source(p,info.width,info.height,dw,dh);
    p.add(F::visible_resolution,dims(info.width,info.height));
    p.add(F::bit_depth,std::to_string(info.depth)+" bits per sample");
    basic(p,F::codec_profile,info.profile);
    basic(p,F::channels,(info.mono?1u:3u)+(info.alpha?1u:0u));
    p.add(F::alpha,info.alpha?"Auxiliary alpha":"None");
    p.add(F::color_model,info.mono?"Grayscale":info.color.matrix==0?"RGB":"YCbCr");
    if(!info.mono)p.add(F::chroma,!info.sx?"4:4:4":!info.sy?"4:2:2":"4:2:0");
    p.add(F::color_range,info.color.full_range?"Full":"Limited");
    if(info.color.primaries!=2)basic(p,F::color_primaries,info.color.primaries);
    if(info.color.transfer!=2)basic(p,F::transfer,info.color.transfer);
    if(info.color.matrix!=2)basic(p,F::color_matrix,info.color.matrix);
    if(!info.mono&&info.sx&&info.sy)basic(p,F::chroma_location,info.chroma_position);
    if(info.grid_rows)p.add(F::grid,dims(info.grid_columns,info.grid_rows));
    std::string orientation;
    for(const auto& value:info.transforms){
        std::string part;
        if(const auto* r=std::get_if<HeifRotation>(&value);r&&r->quarter_turns_ccw)
            part=std::to_string(r->quarter_turns_ccw*90)+" deg CCW";
        else if(const auto* m=std::get_if<HeifMirror>(&value))
            part=m->axis?"Left-right mirror":"Top-bottom mirror";
        else if(std::holds_alternative<HeifAperture>(value))part="Clean aperture";
        if(!part.empty()){if(!orientation.empty())orientation+="; ";orientation+=part;}
    }
    p.add(F::orientation,orientation);
}
void heif(ImageProperties& p,B b,unsigned dw,unsigned dh){
    auto container=parse_bmff(b);
    if(container.av1_brand){avif(p,b,dw,dh);return;}
    if(!container.heif_brand||container.av1_brand||container.sequence_brand)return;
    auto h=parse_heif_for_display(b);
    auto id=h.graph.items.primary_id;auto item=h.graph.items.find(id);
    if(!item)return;
    if(container.vvc_brand&&item->type==fourcc('v','v','c','1')){
        const auto still=inspect_vvc_still(b);
        p.add(F::format,"HEIF");p.add(F::codec,"VVC / H.266");basic(p,F::primary_item,id);
        source(p,still.width,still.height,dw,dh);
        p.add(F::bit_depth,std::to_string(still.depth)+" bits per sample");
        if(still.chroma)p.add(F::chroma,still.chroma==1?"4:2:0":still.chroma==2?"4:2:2":"4:4:4");
        else p.add(F::color_model,"Monochrome");
        return;
    }
    bool grid=item->type==fourcc('g','r','i','d');
    if(!grid&&item->type!=fourcc('h','v','c','1'))return;
    p.add(F::format,"HEIF / HEIC");basic(p,F::primary_item,id);
    project_heif_sdr(h,id,b);
    auto alpha=select_heif_alpha(h,id);
    p.add(F::alpha,alpha?"Auxiliary alpha":"None");
    if(alpha){
        // Same projection as production alpha composition, only local graph.
        std::erase_if(h.graph.references,[&](const auto& r){
            return r.type==fourcc('a','u','x','l')&&r.from==alpha&&r.to.size()==1&&r.to.front()==id;
        });
        std::erase_if(h.graph.associations,[&](const auto& a){
            return a.item_id==alpha&&a.property_index&&
                std::holds_alternative<HeifAux>(h.values[a.property_index-1]);
        });
    }
    auto props=select_heif_image_properties(h,id,grid);
    if(props.spatial)source(p,props.spatial->width,props.spatial->height,dw,dh);
    std::vector<std::uint32_t> tiles{id};
    if(grid){
        auto plan=select_heif_grid(b,h,id);
        p.add(F::grid,dims(plan.grid.columns,plan.grid.rows));
        tiles=std::move(plan.tiles);
        std::sort(tiles.begin(),tiles.end());tiles.erase(std::unique(tiles.begin(),tiles.end()),tiles.end());
    }
    p.add(F::codec,"HEVC");
    std::string transform;
    for(auto v:props.transforms){
        std::string part;
        if(auto q=std::get_if<HeifRotation>(v))part=std::to_string(q->quarter_turns_ccw*90)+" deg CCW";
        else if(auto q=std::get_if<HeifMirror>(v))part=q->axis?"Horizontal-axis mirror":"Vertical-axis mirror";
        if(!part.empty()){if(!transform.empty())transform+="; ";transform+=part;}
    }
    p.add(F::orientation,transform);
    // Do not infer lossy/lossless from codec or profile alone.
    const HevcConfig* first=nullptr;
    bool same=true;std::optional<HevcSps> first_sps;bool same_sps=true;
    for(auto tile:tiles){
        auto t=select_heif_image_properties(h,tile,false);
        auto cfg=t.config;
        if(!first)first=cfg;
        else if(first->luma_depth!=cfg->luma_depth||first->chroma_depth!=cfg->chroma_depth||
            first->chroma_format!=cfg->chroma_format||first->profile_idc!=cfg->profile_idc||first->profile_space!=cfg->profile_space)same=false;
        // hvcC SPS header only; never parse or decode slice entropy.
        std::optional<HevcSps> parsed;
        unsigned count=0;
        for(const auto& ar:cfg->arrays)if(ar.type==33)for(const auto& n:ar.units){
            ++count;
            if(count==1&&n.offset<=b.size()&&n.size<=b.size()-n.offset&&n.size<=1024*1024)
                parsed=parse_hevc_sps(decode_hevc_nal(b.subspan(n.offset,n.size)));
        }
        if(count!=1||!parsed){same_sps=false;continue;}
        auto& x=parsed->core.prefix;
        if(x.chroma!=cfg->chroma_format||x.luma_depth!=cfg->luma_depth||
            (x.chroma&&x.chroma_depth!=cfg->chroma_depth)){same_sps=false;continue;}
        if(!first_sps)first_sps=std::move(parsed);
        else{
            const auto& y=first_sps->core.prefix;
            if(x.width!=y.width||x.height!=y.height||x.display_width!=y.display_width||x.display_height!=y.display_height)same_sps=false;
            const auto& a=first_sps->vui;const auto& c=parsed->vui;
            if(bool(a)!=bool(c)||(a&&c&&(a->signal_present!=c->signal_present||a->full_range!=c->full_range||
                a->color_present!=c->color_present||a->primaries!=c->primaries||a->transfer!=c->transfer||a->matrix!=c->matrix||
                a->chroma_location_present!=c->chroma_location_present||a->chroma_top!=c->chroma_top||a->chroma_bottom!=c->chroma_bottom)))same_sps=false;
        }
    }
    if(first&&same){
        if(!first->chroma_format||first->luma_depth==first->chroma_depth)
            p.add(F::bit_depth,std::to_string(first->luma_depth)+" bits per sample");
        if(first->chroma_format==0)p.add(F::color_model,"Grayscale");
        if(first->chroma_format==1){p.add(F::color_model,"YCbCr");p.add(F::chroma,"4:2:0");}
        if(first->profile_space==0&&first->profile_idc)basic(p,F::codec_profile,first->profile_idc);
    }
    if(props.icc)p.add(F::profile,"ICC profile embedded");
    if(props.nclx){
        p.add(F::profile,"nclx");p.add(F::color_range,props.nclx->full_range?"Full":"Limited");
        if(props.nclx->matrix!=2)basic(p,F::color_matrix,props.nclx->matrix);
        if(props.nclx->primaries!=2)basic(p,F::color_primaries,props.nclx->primaries);
        if(props.nclx->transfer!=2)basic(p,F::transfer,props.nclx->transfer);
    }
    if(first_sps&&same_sps){
        auto& x=first_sps->core.prefix;
        if(!grid){
            p.add(F::coded_resolution,dims(x.width,x.height));
            p.add(F::visible_resolution,dims(x.display_width,x.display_height));
        }
        if(auto& v=first_sps->vui;v){
            if(v->signal_present)p.add(F::color_range,v->full_range?"Full":"Limited");
            if(v->color_present){
                if(v->matrix!=2)basic(p,F::color_matrix,v->matrix);
                if(v->primaries!=2)basic(p,F::color_primaries,v->primaries);
                if(v->transfer!=2)basic(p,F::transfer,v->transfer);
            }
            if(v->chroma_location_present&&x.chroma==1)p.add(F::chroma_location,
                std::to_string(v->chroma_top)+" (top), "+std::to_string(v->chroma_bottom)+" (bottom)");
        }
    }
}

}
bool ImageProperties::add(F f,std::string value){
    auto i=static_cast<unsigned>(f);
    if(i>=values_.size()||!values_[i].empty())return false;
    auto first=value.find_first_not_of(" \t\r\n"),last=value.find_last_not_of(" \t\r\n");
    if(first==std::string::npos)return false;
    value=value.substr(first,last-first+1);
    // Single-line UI and Copy All: reject embedded controls, not valid zero.
    if(std::any_of(value.begin(),value.end(),[](unsigned char c){return c<32||c==127;}))return false;
    values_[i]=std::move(value);return true;
}
std::vector<PropertySection> ImageProperties::sections() const{
    std::vector<PropertySection> result;
    for(unsigned g=0;g<3;++g){
        PropertySection section{static_cast<G>(g),groups[g],{}};
        for(unsigned i=0;i<values_.size();++i)
            if(specs[i].group==section.group&&!values_[i].empty())section.rows.push_back({static_cast<F>(i),specs[i].label,values_[i]});
        if(!section.rows.empty())result.push_back(std::move(section));
    }
    return result;
}
std::string ImageProperties::copy_all() const{
    std::string out;
    for(const auto& section:sections()){
        if(!out.empty())out+="\r\n";
        out+=section.label+"\r\n";
        for(const auto& row:section.rows)out+=row.label+": "+row.value+"\r\n";
    }
    return out;
}
std::string format_iec_size(std::uint64_t bytes){
    constexpr const char* units[]{"B","KiB","MiB","GiB","TiB","PiB","EiB"};
    unsigned u=0;auto n=bytes;
    while(n>=1024&&u<6){n/=1024;++u;}
    if(!u)return std::to_string(bytes)+" B";
    // Round down to hundredths so a value just below a unit boundary
    // cannot display as 1024 of the preceding unit after rounding.
    auto unit=std::uint64_t{1}<<(10*u);
    unsigned fraction=0;auto rem=bytes%unit;
    // Compute floor(100*rem/unit) without overflow (unit <= 2^60).
    std::uint64_t accum=0;
    for(unsigned i=0;i<100;++i){accum+=rem;if(accum>=unit){accum-=unit;++fraction;}}
    return std::to_string(n)+(fraction?std::string(".")+(fraction<10?"0":"")+std::to_string(fraction):"")+" "+units[u];
}
ImageProperties inspect_image_properties(B b,const PropertyFile& f,unsigned dw,unsigned dh){
    ImageProperties p;
    p.add(F::file_name,f.name);p.add(F::file_size,format_iec_size(f.size));
    p.add(F::exact_bytes,std::to_string(f.size));p.add(F::path,f.path);p.add(F::extension,f.extension);
    p.add(F::file_created,f.created);p.add(F::file_modified,f.modified);
    if(dw&&dh){
        p.add(F::resolution,dims(dw,dh));
        p.add(F::megapixels,decimal(static_cast<long double>(dw)*dh/1000000,6)+" MP");
        unsigned d=std::gcd(dw,dh);p.add(F::aspect_ratio,std::to_string(dw/d)+":"+std::to_string(dh/d));
    }
    try{
        if(alternative_raster(b)){
            auto d=extra_info(b);p.add(F::format,std::string(d.format));source(p,d.width,d.height,dw,dh);
        }else if(!camera_signature(b).empty()){
            auto d=camera_info(b);
            p.add(F::format,std::string(d.format));p.add(F::model,std::string(d.model));
            p.add(F::codec,d.format=="CRW"&&!d.bayer?"Complementary CFA":d.format=="X3F"?"Foveon X3":d.format=="SRF"?"Sony RGBE":d.super_ccd?"Super CCD":d.channels==4||(d.channels==3&&d.compression==34713)?"YCbCr 4:2:2":d.channels==3?"RGB":!d.bayer?"Monochrome":d.xtrans?"X-Trans CFA":"Bayer CFA");
            p.add(F::bit_depth,std::to_string(d.depth)+" bits per sample");
            p.add(F::color_model,d.format=="CRW"&&!d.bayer?"GMCY":d.format=="X3F"?"Linear RGB":d.format=="SRF"?"RGBE":d.super_ccd?"Super CCD":d.channels>=3?"Linear RGB":!d.bayer?"Monochrome":d.xtrans?"X-Trans RGB":"Bayer RGB");
            basic(p,F::channels,d.channels==4?3u:d.channels);basic(p,F::orientation,d.orientation);
            source(p,d.width,d.height,dw,dh);
            if(d.format!="X3F"&&d.format!="RAF"&&d.format!="CR3")inspect_tiff_metadata(p,b,false);
        }else if(has_cr2_signature(b)||has_dng_signature(b)){
            const bool canon=has_cr2_signature(b);
            auto d=canon?cr2_info(b):dng_info(b);
            p.add(F::format,canon?"CR2":d.compression==9?"GPR":"DNG");p.add(F::codec,d.bayer?"Bayer CFA":"Linear RAW");
            p.add(F::compression,d.compression==9?"VC-5":d.compression==1?"Uncompressed":d.compression==7?"Lossless JPEG":
                d.compression==34892?"Lossy JPEG":d.compression==5?"LZW":d.compression==32773?"PackBits":"Deflate");
            p.add(F::bit_depth,std::to_string(d.depth)+" bits per sample");
            p.add(F::color_model,d.bayer?"Bayer RGB":d.channels==3?"Linear RGB":"Monochrome");
            basic(p,F::channels,d.channels);basic(p,F::orientation,d.orientation);
            source(p,d.width,d.height,dw,dh);
            inspect_tiff_metadata(p,b,false);
        }else if(has_j2k_signature(b)){
            auto info=j2k_info(b);
            p.add(F::format,info.highThroughput?(b[0]?"HTJ2K (JHC)":"HTJ2K (JPH)"):
                  (b[0]?"JPEG 2000 (J2K)":"JPEG 2000 (JP2)"));
            p.add(F::codec,info.highThroughput?"JPEG 2000 Part 15":"JPEG 2000 Part 1");
            p.add(F::bit_depth,std::to_string(info.precision)+" bits per sample");
            source(p,info.width,info.height,dw,dh);
        }else if(has_jxl_signature(b)){
            auto j=jxl_info(b);
            p.add(F::format,"JPEG XL");p.add(F::codec,j.modular?"Modular":"VarDCT");
            p.add(F::bit_depth,std::to_string(j.depth)+" bits per sample");
            p.add(F::color_model,j.gray?"Grayscale":j.xyb?"XYB":j.ycbcr?"YCbCr":"RGB");
            p.add(F::alpha,j.alpha?(j.associated?"Associated":"Straight"):"None");
            basic(p,F::channels,(j.gray?1u:3u)+j.extras);
            if(!j.icc){basic(p,F::color_primaries,j.primaries);if(!j.gamma)basic(p,F::transfer,j.transfer);}
            basic(p,F::frame_count,j.frames);
            if(j.animated)p.add(F::loops,j.loops?std::to_string(j.loops):"Infinite");
            basic(p,F::orientation,j.orientation);
            source(p,j.width,j.height,dw,dh);
        }else if(match(b,0,"BM")){
            if(b.size()<26)return p;
            auto dib=number(b,14,4,true);
            const bool core=dib==12;
            if((!core&&(b.size()<54||dib<40))||number(b,core?22:26,2,true)!=1)return p;
            auto w=number(b,18,core?2:4,true),raw=number(b,core?20:22,core?2:4,true);
            auto d=number(b,core?24:28,2,true),mode=core?0:number(b,30,4,true);
            if(!w||w>0x7fffffffu||!raw||raw==0x80000000u||mode>6||mode==4||mode==5)return p;
            auto h=(raw&0x80000000u)?0u-raw:raw;
            const bool masks=mode==3||mode==6;
            p.add(F::format,"BMP");p.add(F::codec,mode==1?"BI_RLE8":mode==2?"BI_RLE4":masks?"BI_BITFIELDS":"BI_RGB");
            p.add(F::compression,mode==1||mode==2?"Run-length":"Uncompressed");
            p.add(F::color_model,d<=8?"Indexed":"RGB");
            if(!masks&&d!=16)p.add(F::bit_depth,"8 bits per color sample");
            basic(p,F::stored_bits,d);
            p.add(F::alpha,masks&&b.size()>=70&&(dib>=56||mode==6)&&number(b,66,4,true)?"Straight":"None");
            source(p,w,h,dw,dh);
        }else if(b.size()>=2&&b[0]==255&&b[1]==216)jpeg(p,b,dw,dh);
        else if(match(b,0,std::string_view("\x89PNG\r\n\x1a\n",8)))png(p,b,dw,dh);
        else if(has_gif_signature(b)&&b.size()>=13){
            auto w=number(b,6,2,true),h=number(b,8,2,true);
            if(w&&h){p.add(F::format,"GIF");p.add(F::codec,"LZW");p.add(F::compression,"Lossless");
                p.add(F::color_model,"Indexed");source(p,w,h,dw,dh);}
        }else if(b.size()>=4&&((match(b,0,"II")&&(number(b,2,2,true)==42||number(b,2,2,true)==43))||
            (match(b,0,"MM")&&(number(b,2,2)==42||number(b,2,2)==43)))){
            auto subtype=tiff_format(TiffInput(b));
            p.add(F::format,subtype.empty()?((b[2]==43||b[3]==43)?"BigTIFF":"TIFF"):std::string(subtype));
            inspect_tiff_metadata(p,b,true,dw,dh);
        }else if(has_webp_signature(b))webp(p,b,dw,dh);
        else if(match(b,4,"ftyp"))heif(p,b,dw,dh);
        else if(scene_signature(b)){
            auto scene=parse_scene(b);
            p.add(F::format,std::string(scene.info.format));
            source(p,scene.info.width,scene.info.height,dw,dh);
            if(scene.frames<=200000){
                if(scene.pages>1)basic(p,F::page_count,scene.pages);else basic(p,F::frame_count,scene.frames);
                if(scene.frames>1){
                    std::uint64_t duration=0;
                    for(unsigned i=0;i<scene.frames;++i)duration+=scene.delay(i);
                    p.add(F::duration,std::to_string(duration)+" ms per play");
                    p.add(F::loops,scene.plays?std::to_string(scene.plays)+" total plays":"Infinite");
                }
            }
        }
        else if(auto d=extra_info(b);!d.format.empty()){
            p.add(F::format,std::string(d.format));source(p,d.width,d.height,dw,dh);
        }else if(professional_signature(b)){
            const auto d=professional_info(b);
            p.add(F::format,std::string(d.format));
            p.add(F::compression,std::string(d.compression));
            p.add(F::color_model,std::string(d.model));
            p.add(F::bit_depth,std::to_string(d.depth)+(d.format=="TGA"||d.format=="HDR"?" bits per pixel":" bits per sample"));
            basic(p,F::channels,d.channels);
            source(p,d.width,d.height,dw,dh);
        }
    }catch(const std::runtime_error&){/* Optional inspection must not invalidate the viewed image. */}
    inspect_format_metadata(p,b);
    inspect_container_metadata(p,b);
    return p;
}
}
