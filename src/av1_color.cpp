#include "av1_color.hpp"
#include <algorithm>
#include <stdexcept>
namespace cpv {
namespace {
struct Axis{unsigned a,b,frac;};
Axis locate(unsigned x,unsigned sub,unsigned offset,unsigned n){
    if(!sub)return {x,x,0};
    const unsigned q=static_cast<unsigned>(std::clamp(2*int(x)-int(offset),0,4*int(n-1)));
    return {q/4,std::min(q/4+1,n-1),q%4};
}
int interp(const Av1NativePlane& p,Axis x,Axis y){
    auto at=[&](unsigned i,unsigned j){return int(p.samples[std::size_t(j)*p.width+i]);};
    return int((4-x.frac)*(4-y.frac))*at(x.a,y.a)+int(x.frac*(4-y.frac))*at(x.b,y.a)
         + int((4-x.frac)*y.frac)*at(x.a,y.b)+int(x.frac*y.frac)*at(x.b,y.b);
}
std::uint8_t channel(std::int64_t n,std::int64_t d){
    if(n<=0)return 0;
    if(n>=d)return 255;
    return static_cast<std::uint8_t>((n*255+d/2)/d);
}
}
Image av1_to_bgra(const Av1NativeRaster& r){
    const auto& s=r.sequence;
    const unsigned d=s.depth,w=r.planes[0].width,h=r.planes[0].height;
    if(r.grain_pending||(d!=8&&d!=10&&d!=12)||s.mono>1||s.sx>1||s.sy>s.sx||s.full_range>1||
       s.chroma_position>2||!w||!h||w>65536||h>65536||
       std::uint64_t(w)*h>64ull*1024*1024||r.plane_count!=(s.mono?1u:3u))
        throw std::runtime_error("AV1 color context");
    // Reject unsupported transfer rather than silently render HDR as SDR.
    switch(s.transfer){case 1:case 2:case 4:case 5:case 6:case 7:case 13:case 14:case 15:break;
        default:throw Av1FrameUnsupported("AV1 color transfer deferred");}
    if(s.primaries>255)throw std::runtime_error("AV1 color primaries");
    const int max=(1<<d)-1,step=1<<(d-8);
    const int ymin=s.full_range?0:16*step,yr=s.full_range?max:219*step,cr=s.full_range?max:224*step;
    for(unsigned p=0;p<3;++p){
        const auto& a=r.planes[p];
        if(p>=r.plane_count){
            if(a.width||a.height||!a.samples.empty())throw std::runtime_error("AV1 color excess plane");
            continue;
        }
        const unsigned sx=p?s.sx:0,sy=p?s.sy:0;
        if(a.width!=((w+sx)>>sx)||a.height!=((h+sy)>>sy)||a.samples.size()!=std::size_t(a.width)*a.height||
           std::any_of(a.samples.begin(),a.samples.end(),[&](auto v){return v>max;}))
            throw std::runtime_error("AV1 color plane geometry/sample");
    }
    const bool rgb=s.matrix==0&&!s.mono;
    if(rgb&&(s.sx||s.sy))throw std::runtime_error("AV1 identity subsampling");
    std::int64_t kr=2990,kb=1140;
    switch(s.matrix){
        case 0:case 2:case 5:case 6:break;
        case 1:kr=2126;kb=722;break;
        case 4:kr=3000;kb=1100;break;
        case 7:kr=2120;kb=870;break;
        case 9:kr=2627;kb=593;break;
        default:throw Av1FrameUnsupported("AV1 color matrix deferred");
    }
    const std::int64_t k=10000,kg=k-kr-kb;
    // Common denominator for normalized luma, chroma and exact bilinear
    // interpolation. Clip only at the final 8-bit quantization; all
    // products (including *255) fit int64 for 12-bit samples.
    const std::int64_t den=std::int64_t(yr)*16*cr*k*kg;
    const std::int64_t cy=16*cr*k*kg,cb=2*(k-kb)*yr*kg,cv=2*(k-kr)*yr*kg;
    const std::int64_t gu=2*kb*(k-kb)*yr,gv=2*kr*(k-kr)*yr;
    // AV1 CSP_VERTICAL: horizontal co-site, vertical center.
    // CSP_COLOCATED: co-site on both axes. 422 unspecified is centered.
    const unsigned ox=s.chroma_position?0:1,oy=s.chroma_position==2?0:1;
    std::vector<Axis> xs;
    if(!s.mono&&!rgb){
        xs.reserve(w);for(unsigned x=0;x<w;++x)xs.push_back(locate(x,s.sx,ox,r.planes[1].width));
    }
    Image im{w,h,std::vector<std::uint8_t>(std::size_t(w)*h*4)};
    for(unsigned y=0;y<h;++y){
        Axis ay{};if(!s.mono&&!rgb)ay=locate(y,s.sy,oy,r.planes[1].height);
        for(unsigned x=0;x<w;++x){
            const auto pos=std::size_t(y)*w+x;
            auto* dst=im.pixels.data()+4*pos;
            const int l=int(r.planes[0].samples[pos])-ymin;
            if(s.mono){
                dst[0]=dst[1]=dst[2]=channel(l,yr);
            }else if(rgb){
                // AV1 identity orders the planes G, B, R.
                dst[0]=channel(int(r.planes[1].samples[pos])-ymin,yr);
                dst[1]=channel(l,yr);
                dst[2]=channel(int(r.planes[2].samples[pos])-ymin,yr);
            }else{
                const int u=interp(r.planes[1],xs[x],ay)-16*(1<<(d-1));
                const int v=interp(r.planes[2],xs[x],ay)-16*(1<<(d-1));
                const auto a=std::int64_t(l)*cy;
                dst[0]=channel(a+cb*u,den);dst[1]=channel(a-gu*u-gv*v,den);dst[2]=channel(a+cv*v,den);
            }
            dst[3]=255;
        }
    }
    return im;
}
}
