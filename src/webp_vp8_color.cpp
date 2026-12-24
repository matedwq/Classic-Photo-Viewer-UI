#include "chroma_pair.hpp"
#include <array>
#include "webp_vp8.hpp"
#include "raw_parallel.hpp"
#include <algorithm>
#include <stdexcept>
namespace cpv {
namespace {
constexpr std::size_t budget=256u*1024u*1024u;
void check(const Vp8Plane& p,unsigned w,unsigned h){
    if(p.width!=w||p.height!=h||p.stride<w||p.padded_height<h||
       p.padded_height>budget/p.stride||
       p.pixels.size()!=std::size_t(p.stride)*p.padded_height)
        throw std::runtime_error("VP8 color plane geometry");
}
int scaled(int value,int coefficient){return value*coefficient/256;}
std::uint8_t channel(int v){
    // Negative values clip to zero, so no signed shift is needed.
    return static_cast<std::uint8_t>(std::clamp(v,0,255*64)/64);
}
}
Image vp8_to_bgra(const Vp8Yuv& p){
    const unsigned w=p.y.width,h=p.y.height;
    if(!w||!h||w>16383||h>16383||std::size_t(w)>budget/4/h)
        throw std::runtime_error("VP8 color raster budget");
    check(p.y,w,h);check(p.u,(w+1)/2,(h+1)/2);check(p.v,(w+1)/2,(h+1)/2);
    Image result{w,h,std::vector<std::uint8_t>(std::size_t(w)*h*4)};
    raw::rows(h,w,[&](unsigned first,unsigned last){
        constexpr unsigned chunk=256;
        std::array<std::uint8_t,chunk> blue,red;
        for(unsigned y=first;y<last;++y){
            const unsigned row=y/2;
            const unsigned other=y%2?std::min(row+1,p.u.height-1):(row?row-1:0);
            const auto* luma=p.y.pixels.data()+std::size_t(y)*p.y.stride;
            auto* dst=result.pixels.data()+std::size_t(y)*w*4;
            for(unsigned x=0;x<w;x+=chunk){
                const unsigned count=std::min(chunk,w-x);
                auto expand=[&](const Vp8Plane& plane,auto& data){
                    auto at=[&](unsigned n){return plane.pixels.data()+std::size_t(n)*plane.stride;};
                    chroma::expand(at(row),at(other),plane.width,x,count,data.data());
                };
                expand(p.u,blue);expand(p.v,red);
                // BT.601 with per-product truncation and the original rounding bias.
                for(unsigned i=0;i<count;++i){
                    const int l=scaled(luma[x+i],19077),u=blue[i],v=red[i];
                    auto* q=dst+4*(x+i);
                    q[0]=channel(l+scaled(u,33050)-17685);
                    q[1]=channel(l-scaled(u,6419)-scaled(v,13320)+8708);
                    q[2]=channel(l+scaled(v,26149)-14234);
                    q[3]=255;
                }
            }
        }
    });
    return result;
}
Image decode_vp8(std::span<const std::uint8_t> payload){
    return vp8_to_bgra(decode_vp8_filtered(payload));
}
}
