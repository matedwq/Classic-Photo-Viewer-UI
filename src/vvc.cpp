#include "vvc.hpp"
#include "heif_direct.hpp"
#include "hevc_inverse_transform.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <stdexcept>

namespace cpv {
namespace {
using Bytes=std::span<const std::uint8_t>;
void check(bool ok){
    if(!ok)throw std::runtime_error("Invalid or unsupported VVC image");
}
struct Reader {
    Bytes data;
    Bytes take(unsigned n){
        check(n<=data.size());
        auto b=data.first(n);
        data=data.subspan(n);
        return b;
    }
    unsigned get(unsigned n=1){
        unsigned v=0;
        for(auto x:take(n))v=(v<<8)|x;
        return v;
    }
};
// Header inspection stops before entropy decoding.
// De-escape on demand, without copying a potentially large slice payload.
struct Bits {
    Reader r;
    unsigned left{},current{},zeros{};
    bool unescaped{};
    unsigned read(unsigned n=1){
        unsigned value=0;
        while(n--){
            if(!left){
                current=r.get();
                if(!unescaped&&zeros==2){
                    check(current>=3);
                    if(current==3){
                        current=r.get();check(current<=3);zeros=0;
                    }
                }
                zeros=current?0:zeros+1;
                left=8;
            }
            value=(value<<1)|((current>>--left)&1);
        }
        return value;
    }
    unsigned ue(){
        unsigned bits=0;
        while(!read())check(++bits<=20);
        return ((1u<<bits)|read(bits))-1;
    }
    int se(){int v=int(ue());return v%2?(v+1)/2:-v/2;}
    void align(){check(!read(left));}
    void stop(bool padded=false){
        check(read());align();
        if(padded)while(!r.data.empty())check(!r.get());
        check(r.data.empty());
    }
};
struct Parser {
    VvcStill info;
    unsigned layers{},length{},sid{},pid{},maxWidth{},maxHeight{};
    bool sequence{},picture{},separate{},ptl{},inter{};
    unsigned ctu{};
    Bits seq{},pic{},ph{},slice{};
    std::optional<Bits> aps[8];
    unsigned left{},top{},right{},bottom{};
    void window(Bits& b){
        unsigned dx=info.chroma==1||info.chroma==2?2:1,dy=info.chroma==1?2:1;
        left=b.ue()*dx;right=b.ue()*dx;top=b.ue()*dy;bottom=b.ue()*dy;
    }
    void sps(Bits& b){
        check(!sequence&&!picture);
        sid=b.read(4);
        check(!b.read(4)); // no external video parameter set
        check(b.read(3)+1==layers&&b.read(2)==info.chroma);
        ctu=5+b.read(2);check(ctu<=7);
        ptl=b.read()!=0;
        if(ptl){
            check(b.read(7)==info.profile);
            b.read();
            check(b.read(8)==info.level);
            b.read(2);
            check(!b.read()); // general constraints not present
            b.align();
            unsigned sublevels=0;
            for(unsigned i=1;i<layers;++i)sublevels+=b.read();
            b.align();
            while(sublevels--)b.read(8);
            check(!b.read(8)); // no additional subprofiles
        }
        b.read();
        if(b.read())b.read();
        maxWidth=b.ue();maxHeight=b.ue();
        check(maxWidth&&maxHeight&&maxWidth<=65535&&maxHeight<=65535);
        if(b.read())window(b);
        check(!b.read()&&b.ue()+8==info.depth); // no subpictures
        seq=b;sequence=true;
    }
    void pps(Bits& b){
        check(sequence&&!picture);
        pid=b.read(6);
        check(b.read(4)==sid&&!b.read());
        info.width=b.ue();info.height=b.ue();
        check(info.width&&info.height&&info.width<=maxWidth&&info.height<=maxHeight);
        if(b.read()){
            check(info.width!=maxWidth||info.height!=maxHeight);
            window(b);
        }else if(info.width!=maxWidth||info.height!=maxHeight)left=right=top=bottom=0;
        check(left+right<info.width&&top+bottom<info.height);
        info.width-=left+right;info.height-=top+bottom;
        pic=b;picture=true;
    }
    void header(Bits& b){
        check(picture&&b.read());
        b.read();
        check(!b.read()); // IDR, not gradual decoder refresh
        inter=b.read()!=0;
        if(inter)check(b.read());
        check(b.ue()==pid);
    }
    void unit(Bytes nal,unsigned declared=0){
        check(nal.size()>2&&!nal[0]&&(nal[1]&7)==1);
        const unsigned type=nal[1]>>3;
        Bits b{{nal.subspan(2)}};
        if(type==17){
            check((!declared||declared==type)&&!info.slices);
            if(!b.read(3)){
                unsigned id=b.read(5);check(id<8&&!aps[id]);
                aps[id]=b;
            }
            return;
        }
        if(declared){
            check(type==declared);
            if(type==15)sps(b);
            else if(type==16)pps(b);
            else check(type==23);
            return;
        }
        switch(type){
        case 20:case 23:check(!info.slices);break;
        case 24:check(info.slices!=0);break;
        case 19:
            check(!info.slices&&!separate);
            header(b);ph=b;separate=true;break;
        case 7:case 8:
            if(b.read()){
                check(!separate&&!info.slices);header(b);
            }else check(separate);
            slice=b;++info.slices;break;
        default:check(false);
        }
    }
    void config(Bytes data){
        Reader r{data};
        check(!r.get(4));
        unsigned flags=r.get();
        check((flags&249)==249);
        length=((flags>>1)&3)+1;check(length!=3);
        unsigned set=r.get(2);
        layers=(set>>4)&7;info.chroma=set&3;
        check(layers&&layers<=7&&!(set>>7));
        unsigned depth=r.get();check((depth&31)==31);
        info.depth=8+(depth>>5);
        unsigned constraint=r.get();check(constraint==1);
        info.profile=r.get()>>1;info.level=r.get();
        check(!(r.get()&63));
        if(layers>1){
            unsigned present=r.get();
            check(!(present>>(layers-1)));
            for(;present;present>>=1)if(present&1)r.get();
        }
        unsigned subprofiles=r.get();
        r.take(subprofiles*4);
        unsigned w=r.get(2),h=r.get(2);
        r.get(2);
        unsigned arrays=r.get();check(arrays&&arrays<=32);
        while(arrays--){
            auto v=r.get();check(!(v&96));
            auto count=r.get(2);check(count&&count<=64&&(v&31));
            while(count--)unit(r.take(r.get(2)),v&31);
        }
        check(r.data.empty()&&picture&&maxWidth==w&&maxHeight==h);
    }
};
Parser parse(Bytes bytes,const HeifProperties& g){
    const auto* item=g.items.find(g.items.primary_id);
    check(item&&item->type==fourcc('v','v','c','1')&&item->located&&item->extents.size()==1);
    Parser p;
    unsigned width=0,height=0;
    for(auto a:g.associations)if(a.item_id==item->id&&a.property_index){
        auto box=g.properties.at(a.property_index-1);
        auto data=bytes.subspan(box.payload_offset,box.payload_size);
        if(box.type==fourcc('v','v','c','C')){
            check(!p.sequence&&a.essential);
            p.config(data);
        }else if(box.type==fourcc('i','s','p','e')){
            Reader r{data};
            check(!width&&data.size()==12&&!r.get(4));
            width=r.get(4);height=r.get(4);
            check(width&&height);
        }
    }
    check(p.picture&&width==p.info.width&&height==p.info.height);
    auto extent=item->extents.front();
    Reader r{bytes.subspan(extent.offset,extent.size)};
    for(unsigned i=0;!r.data.empty();++i){
        check(i<1024);
        p.unit(r.take(r.get(p.length)));
    }
    check(p.info.slices!=0);
    return p;
}
#include "vvc_intra.inc"
}
VvcStill inspect_vvc_still(Bytes b){return parse(b,parse_heif_properties(b)).info;}
HevcVisiblePicture decode_vvc_intra(Bytes b,std::uint64_t limit){
    return reconstruct(parse(b,parse_heif_properties(b)),limit);
}
Image decode_vvic(Bytes b,std::uint64_t limit,unsigned workers){
    auto h=parse_heif_for_display(b);
    auto id=h.graph.items.primary_id;
    auto props=select_heif_image_properties(h,id,false,false,true);
    for(const auto& r:h.graph.references){
        if((r.from==id&&(r.type==fourcc('p','r','e','m')||r.type==fourcc('d','i','m','g')))||
           (r.type==fourcc('a','u','x','l')&&std::ranges::find(r.to,id)!=r.to.end()))
            throw HeifUnsupported("Dependent VVC image");
    }
    auto spec=parse(b,h.graph);
    if(props.pixel_info){
        const auto& d=props.pixel_info->depths;
        // Some writers describe a single shared bit depth for all planes.
        // SPS and vvcC have already agreed on chroma and precision.
        check((d.size()==1||(spec.info.chroma&&d.size()==3))&&
              std::ranges::all_of(d,[&](unsigned n){return n==spec.info.depth;}));
    }
    auto samples=reconstruct(spec,limit);
    auto color=resolve_heif_color(samples.vui,props.nclx);
    return apply_heif_transforms(render_heif_srgb(samples,color,b,props.icc,workers),props);
}
}
