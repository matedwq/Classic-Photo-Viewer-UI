#include "hevc_color.hpp"
#include "heif_parallel.hpp"
#include <algorithm>
#include <stdexcept>
namespace cpv {
namespace {
[[noreturn]] void fail(const char* s){throw std::runtime_error(s);}
struct Axis {unsigned a,b,w;};
Axis axis(unsigned x,unsigned offset,unsigned n){
    unsigned q=static_cast<unsigned>(std::clamp(2*int(x)-int(offset),0,4*int(n-1)));
    unsigned a=q/4;
    return {a,std::min(a+1,n-1),q%4};
}
int interp16(const HevcSamplePlane& p,Axis x,Axis y){
    auto at=[&](unsigned i,unsigned j){return int(p.samples[std::size_t(j)*p.width+i]);};
    return int((4-x.w)*(4-y.w))*at(x.a,y.a)+int(x.w*(4-y.w))*at(x.b,y.a)+
        int((4-x.w)*y.w)*at(x.a,y.b)+int(x.w*y.w)*at(x.b,y.b);
}
struct Coefficients {
    std::int64_t den,y,r,b,gu,gv;
    unsigned ymin,mid;
};
Coefficients coefficients(unsigned depth,const HevcColorConfig& cfg){
    // ITU-T H.273 non-constant luminance matrix coefficients, scaled by 10000.
    std::int64_t kr,kb;
    switch(cfg.matrix){
    case 1:kr=2126;kb=722;break;
    case 2:case 5:case 6:kr=2990;kb=1140;break;
    case 9:kr=2627;kb=593;break;
    default:fail("HEVC unsupported colour matrix");
    }
    // Only ordinary SDR nonlinear transfer codes and unspecified are accepted.
    // No silent PQ, HLG, linear-light, log or other transfer interpretation.
    switch(cfg.transfer){case 1:case 2:case 4:case 5:case 6:case 7:case 13:case 14:case 15:break;
    default:fail("HEVC unsupported colour transfer");}
    if(cfg.location>5||cfg.primaries>255)fail("HEVC colour metadata");
    std::int64_t k=10000,kg=k-kr-kb,scale=1LL<<(depth-8);
    std::int64_t yr=cfg.full_range?(1LL<<depth)-1:219*scale;
    std::int64_t cr=cfg.full_range?(1LL<<depth)-1:224*scale;
    // Common rational denominator; no intermediate rounding of interpolated
    // chroma or 10-bit samples. All bounds fit signed 64-bit, including *255.
    return {yr*16*cr*k*kg,16*cr*k*kg,2*(k-kr)*yr*kg,
        2*(k-kb)*yr*kg,2*kb*(k-kb)*yr,2*kr*(k-kr)*yr,
        cfg.full_range?0u:unsigned(16*scale),1u<<(depth-1)};
}
std::uint8_t channel(std::int64_t num,std::int64_t den){
    if(num<=0)return 0;
    if(num>=den)return 255;
    return static_cast<std::uint8_t>((num*255+den/2)/den);
}
}
HevcColorConfig hevc_vui_color(const std::optional<HevcVui>& v){
    HevcColorConfig c;
    if(v){
        if(v->field_seq)fail("HEVC field colour unsupported");
        if(v->signal_present){
            c.full_range=v->full_range;
            if(v->color_present){c.matrix=v->matrix;c.primaries=v->primaries;c.transfer=v->transfer;}
        }
        if(v->chroma_location_present){
            if(v->chroma_top!=v->chroma_bottom)fail("HEVC differing field chroma locations");
            c.location=v->chroma_top;
        }
    }
    return c;
}
Image hevc_to_bgra(const HevcVisiblePicture& p,const HevcColorConfig& cfg,unsigned workers){
    const unsigned w=p.planes[0].width,h=p.planes[0].height,d=p.bit_depth;
    if(!w||!h||w>30000||h>30000||(d!=8&&d!=10)||p.chroma>1||
       std::uint64_t(w)*h>256ULL*1024*1024/4)
        fail("HEVC BGRA raster budget/format");
    unsigned comps=p.chroma?3:1,max=(1u<<d)-1;
    for(unsigned c=0;c<3;++c){
        const auto& q=p.planes[c];unsigned s=c?2:1;
        if(c>=comps){
            if(q.width||q.height||!q.samples.empty())fail("HEVC BGRA unexpected plane");
            continue;
        }
        if(q.width!=(w+s-1)/s||q.height!=(h+s-1)/s||
           q.samples.size()!=std::size_t(q.width)*q.height||
           std::any_of(q.samples.begin(),q.samples.end(),[&](auto v){return v>max;}))
            fail("HEVC BGRA plane");
    }
    const auto k=coefficients(d,cfg);
    // CICP siting in half-luma-sample units: left/center, top/center/bottom.
    constexpr unsigned sx[]{0,1,0,1,0,1},sy[]{1,1,0,0,2,2};
    std::vector<Axis> ax;
    if(p.chroma){
        ax.reserve(w);
        for(unsigned x=0;x<w;++x)ax.push_back(axis(x,sx[cfg.location],p.planes[1].width));
    }
    Image out{w,h,std::vector<std::uint8_t>(std::size_t(w)*h*4)};
    auto row=[&](unsigned y){
        Axis ay{};if(p.chroma)ay=axis(y,sy[cfg.location],p.planes[1].height);
        for(unsigned x=0;x<w;++x){
            auto pos=std::size_t(y)*w+x;auto* dst=out.pixels.data()+4*pos;
            auto l=(std::int64_t(p.planes[0].samples[pos])-k.ymin)*k.y;
            std::int64_t u=0,v=0;
            if(p.chroma){
                u=interp16(p.planes[1],ax[x],ay)-16*int(k.mid);
                v=interp16(p.planes[2],ax[x],ay)-16*int(k.mid);
            }
            dst[0]=channel(l+k.b*u,k.den);
            dst[1]=channel(l-k.gu*u-k.gv*v,k.den);
            dst[2]=channel(l+k.r*v,k.den);
            dst[3]=255;
        }
    };
    if(std::uint64_t(w)*h<512*1024)workers=1;
    heif_parallel_for(0,(h+31)/32,workers,[&](std::size_t strip){
        const unsigned first=static_cast<unsigned>(strip)*32;
        for(unsigned y=first;y<std::min(first+32,h);++y)row(y);
    });
    return out;
}
Image hevc_to_bgra(const HevcVisiblePicture& p){return hevc_to_bgra(p,hevc_vui_color(p.vui));}
} // namespace cpv
