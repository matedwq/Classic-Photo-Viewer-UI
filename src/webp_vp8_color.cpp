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
                unsigned i=0;
#ifdef CPV_ARM64
                // All scaled terms are nonnegative and the largest biased
                // sum fits 16 bits. Saturate only after the separate shifts.
                if(!decode_policy.scalar)for(;i+8<=count;i+=8){
                    // Every sample is <=255. A signed doubling high
                    // multiply of x*128 by c gives floor(x*c/256).
                    // Split the one coefficient above INT16_MAX at
                    // 32768, an exact multiple of the denominator.
                    auto mul=[](uint16x8_t a,std::uint16_t c){
                        auto shifted=vshlq_n_u16(a,7);
                        auto scaled=vqdmulhq_s16(vreinterpretq_s16_u16(shifted),
                                                vdupq_n_s16(static_cast<std::int16_t>(c&32767)));
                        auto product=vreinterpretq_u16_s16(scaled);
                        return c<32768?product:vaddq_u16(product,shifted);
                    };
                    const auto l=mul(vmovl_u8(vld1_u8(luma+x+i)),19077);
                    const auto u=vmovl_u8(vld1_u8(blue.data()+i));
                    const auto v=vmovl_u8(vld1_u8(red.data()+i));
                    auto clip=[](uint16x8_t a,uint16x8_t b){return vqshrn_n_u16(vqsubq_u16(a,b),6);};
                    uint8x8x4_t result8;
                    result8.val[0]=clip(vaddq_u16(l,mul(u,33050)),vdupq_n_u16(17685));
                    result8.val[1]=clip(vaddq_u16(l,vdupq_n_u16(8708)),vaddq_u16(mul(u,6419),mul(v,13320)));
                    result8.val[2]=clip(vaddq_u16(l,mul(v,26149)),vdupq_n_u16(14234));
                    result8.val[3]=vdup_n_u8(255);
                    vst4_u8(dst+4*(x+i),result8);
                }
#endif
                for(;i<count;++i){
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
