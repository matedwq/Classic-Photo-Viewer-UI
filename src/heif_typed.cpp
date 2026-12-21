#include "heif_typed.hpp"
#include <bit>
#include <stdexcept>
#include <utility>
namespace cpv {
namespace {
using Bytes=std::span<const std::uint8_t>;
constexpr std::size_t budget=256u*1024u*1024u;
[[noreturn]] void fail(const char* s){throw std::runtime_error(s);}
struct Cursor{
    Bytes b;std::size_t origin{},p{};
    std::size_t left()const{return b.size()-p;}
    std::uint64_t read(unsigned n){
        if(n>8||n>left())fail("HEIF typed field bounds");
        std::uint64_t v=0;while(n--)v=(v<<8)|b[p++];return v;
    }
    std::uint8_t u8(){return static_cast<std::uint8_t>(read(1));}
    std::uint16_t u16(){return static_cast<std::uint16_t>(read(2));}
    std::uint32_t u32(){return static_cast<std::uint32_t>(read(4));}
    void full(){if(u32()!=0)fail("HEIF typed fullbox version/flags");}
    HeifExtent range(std::size_t n){if(n>left())fail("HEIF typed range");HeifExtent r{origin+p,n};p+=n;return r;}
    void done(){if(left())fail("HEIF typed trailing bytes");}
};
HevcConfig config(Cursor& c){
    if(c.u8()!=1)fail("HEVC config version");
    HevcConfig h;auto p=c.u8();h.profile_space=p>>6;h.tier=(p&32)!=0;h.profile_idc=p&31;
    h.compatibility=c.u32();h.constraints=c.read(6);h.level_idc=c.u8();
    auto seg=c.u16();if((seg&0xf000)!=0xf000)fail("HEVC config segmentation reserved");h.min_spatial_segmentation=seg&0xfff;
    auto par=c.u8(),ch=c.u8(),l=c.u8(),d=c.u8();
    if((par&0xfc)!=0xfc||(ch&0xfc)!=0xfc||(l&0xf8)!=0xf8||(d&0xf8)!=0xf8)fail("HEVC config reserved bits");
    h.parallelism=par&3;h.chroma_format=ch&3;h.luma_depth=8+(l&7);h.chroma_depth=8+(d&7);
    h.average_frame_rate=c.u16();auto f=c.u8();h.constant_frame_rate=f>>6;h.temporal_layers=(f>>3)&7;
    h.temporal_nested=(f&4)!=0;h.length_bytes=1+(f&3);
    if(h.length_bytes==3)fail("HEVC NAL length width unsupported");
    const auto n=c.u8();std::array<bool,64> seen{};std::size_t count=0;
    // Some libheif writers set bit 6 uniformly on the incomplete VPS,
    // SPS and PPS arrays. Accept only that consistent three-array form.
    const bool legacy=n==3&&c.left()&&c.b[c.p]==0x60;
    for(unsigned j=0;j<n;++j){
        auto a=c.u8();HevcNalArray ar;ar.complete=(a&128)!=0;ar.type=a&63;
        if((legacy?a!=0x60+j:(a&64)!=0)||seen[ar.type])fail("HEVC config array reserved/duplicate");
        seen[ar.type]=true;
        auto num=c.u16();if(num>65536-count)fail("HEVC config NAL count");count+=num;
        ar.units.reserve(num);
        for(unsigned k=0;k<num;++k){
            auto size=c.u16();if(size<2||size>c.left())fail("HEVC config NAL size");
            auto x=c.b[c.p],y=c.b[c.p+1];
            if((x&128)||((x>>1)&63)!=ar.type||!(y&7))fail("HEVC config NAL header");
            ar.units.push_back(c.range(size));
        }
        h.arrays.push_back(std::move(ar));
    }
    c.done();return h;
}
}
static HeifValue property(Bytes bytes,const BmffBox& box,bool display){
    if(bytes.size()>budget||box.payload_offset>bytes.size()||box.payload_size>bytes.size()-box.payload_offset)fail("HEIF property payload bounds");
    Cursor c{bytes.subspan(box.payload_offset,box.payload_size),box.payload_offset};
    switch(box.type){
    case fourcc('i','s','p','e'):{
        c.full();HeifSpatial x{c.u32(),c.u32()};c.done();
        if(!x.width||!x.height)fail("HEIF ispe dimensions");return x;
    }
    case fourcc('p','i','x','i'):{
        c.full();auto n=c.u8();if(!n)fail("HEIF pixi channels");HeifPixelInfo x;
        while(n--){auto d=c.u8();if(!d)fail("HEIF pixi depth");x.depths.push_back(d);}c.done();return x;
    }
    case fourcc('i','r','o','t'):{auto a=c.u8();c.done();if(a>3)fail("HEIF irot reserved");return HeifRotation{a};}
    case fourcc('i','m','i','r'):{auto a=c.u8();c.done();if(a>1)fail("HEIF imir reserved");return HeifMirror{a};}
    case fourcc('c','l','a','p'):{
        HeifAperture x;
        x.width_n=c.u32();x.width_d=c.u32();x.height_n=c.u32();x.height_d=c.u32();
        x.horizontal_n=std::bit_cast<std::int32_t>(c.u32());x.horizontal_d=c.u32();
        x.vertical_n=std::bit_cast<std::int32_t>(c.u32());x.vertical_d=c.u32();c.done();
        if(!x.width_n||!x.height_n||!x.width_d||!x.height_d||!x.horizontal_d||!x.vertical_d)fail("HEIF clap rational");return x;
    }
    case fourcc('p','a','s','p'):{
        HeifAspect x{c.u32(),c.u32()};c.done();if(!x.horizontal||!x.vertical)fail("HEIF pasp ratio");return x;
    }
    case fourcc('c','o','l','r'):{
        HeifColor x;x.type=c.u32();
        if(x.type==fourcc('n','c','l','x')){
            x.primaries=c.u16();x.transfer=c.u16();x.matrix=c.u16();auto f=c.u8();
            if(f&127)fail("HEIF nclx reserved");x.full_range=(f&128)!=0;c.done();
        }else{
            // Empty optional ICC records carry no colour information. The
            // property selector still rejects essential empty profiles.
            if(!display&&(x.type==fourcc('r','I','C','C')||x.type==fourcc('p','r','o','f'))&&!c.left())fail("HEIF empty ICC");
            x.profile=c.range(c.left());
        }
        return x;
    }
    case fourcc('a','u','x','C'):{
        c.full();HeifAux x;
        while(c.left()&&c.b[c.p]){if(x.type.size()>=4096)fail("HEIF aux type budget");x.type.push_back(static_cast<char>(c.u8()));}
        if(x.type.empty()||c.u8()!=0)fail("HEIF aux type");
        x.subtype=c.range(c.left());return x;
    }
    case fourcc('h','v','c','C'):return config(c);
    default:return std::monostate{};
    }
}
HeifValue parse_heif_property(Bytes bytes,const BmffBox& box){
    return property(bytes,box,false);
}
static HeifTyped parse(Bytes bytes,std::size_t stream_size,bool display){
    HeifTyped t;t.graph=parse_heif_properties(bytes,stream_size);
    t.values.reserve(t.graph.properties.size());
    std::size_t nal_count=0;
    for(const auto& b:t.graph.properties){
        auto v=property(bytes,b,display);
        if(const auto* c=std::get_if<HevcConfig>(&v))
            for(const auto& a:c->arrays){if(a.units.size()>65536-nal_count)fail("HEIF aggregate NAL budget");nal_count+=a.units.size();}
        t.values.push_back(std::move(v));
    }
    return t;
}
HeifTyped parse_heif_typed(Bytes bytes,std::size_t stream_size){
    return parse(bytes,stream_size,false);
}
HeifTyped parse_heif_for_display(Bytes bytes,std::size_t stream_size){
    return parse(bytes,stream_size,true);
}
}
