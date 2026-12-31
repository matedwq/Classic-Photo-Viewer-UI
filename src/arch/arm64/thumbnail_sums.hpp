#pragma once
#include "neon.hpp"
#include <cstring>
#include "../../decode_policy.hpp"

namespace cpv::pixel_ops {
// Eight adjacent output pixels. Each pair sum fits 17 bits. The two
// rounded shifts implement floor((sum + 510) / 1020) exactly:
// t = floor((sum + 2) / 4) + 127 <= 65152, then floor(t / 255).
inline unsigned half_bgra(const std::uint8_t* top,const std::uint8_t* bottom,
                          std::uint8_t* dst,unsigned width,bool& transparent) noexcept {
    unsigned i=0;
    auto minimum=vdup_n_u8(255);
    for(;i+8<=width;i+=8){
        const auto a=vld4q_u8(top+8*i);
        const auto b=vld4q_u8(bottom+8*i);
        const auto aa=a.val[3],ba=b.val[3];
        uint8x8x4_t out;
        out.val[3]=vrshrn_n_u16(vpadalq_u8(vpaddlq_u8(aa),ba),2);
        minimum=vmin_u8(minimum,out.val[3]);
        if(vminvq_u8(vandq_u8(aa,ba))==255){
            for(unsigned k=0;k<3;++k)
                out.val[k]=vrshrn_n_u16(vpadalq_u8(vpaddlq_u8(a.val[k]),b.val[k]),2);
        }else{
            for(unsigned k=0;k<3;++k){
                auto lo=vpaddlq_u16(vmull_u8(vget_low_u8(a.val[k]),vget_low_u8(aa)));
                auto hi=vpaddlq_u16(vmull_high_u8(a.val[k],aa));
                lo=vpadalq_u16(lo,vmull_u8(vget_low_u8(b.val[k]),vget_low_u8(ba)));
                hi=vpadalq_u16(hi,vmull_high_u8(b.val[k],ba));
                const auto sum=vcombine_u16(vrshrn_n_u32(lo,2),vrshrn_n_u32(hi,2));
                const auto t=vaddq_u16(sum,vdupq_n_u16(128));
                out.val[k]=vshrn_n_u16(vsraq_n_u16(t,t,8),8);
            }
        }
        vst4_u8(dst+4*i,out);
    }
    transparent|=vminv_u8(minimum)!=255;
    return i;
}

#ifdef __APPLE__
// Coalesce an exactly constant vertical footprint. Compare all bytes,
// including hidden colour and alpha. Preserve the total integer weight,
// even across fractional box boundaries. Neither edge needs rounding.
template<unsigned Channels>
inline void merge_vertical_run(const std::uint8_t* src,std::size_t stride,unsigned width,
        unsigned& end,unsigned& top,unsigned scale) noexcept {
    if(end<3||stride!=std::size_t(width)*Channels||end>256)return;
    const auto merged=top+(end-1)*scale;
    if(merged<=65535&&!std::memcmp(src,src+stride,end*stride)){
        top=merged;
        end=1;
    }
}
#endif
// Keep BGRA interleaved throughout. Each 16-byte load supplies four
// columns. AND detects any non-opaque alpha while those bytes are hot.
// No intermediate rounding, including at shared fractional boundaries.
template<bool CheckAlpha>
inline bool vertical_bgra(const std::uint8_t* src,std::size_t stride,unsigned width,
                          unsigned end,unsigned top,unsigned bottom,unsigned scale,unsigned* out){
#ifdef __APPLE__
    merge_vertical_run<4>(src,stride,width,end,top,scale);
#endif

    auto all=vdupq_n_u8(255);
    unsigned x=0;
    auto store=[&](unsigned* dst,uint8x8_t a,uint8x8_t b,uint16x8_t sum){
        const auto l=vmovl_u8(a),r=vmovl_u8(b);
        auto total=[&](uint16x4_t u,uint16x4_t v,uint16x4_t s){
            auto edges=vmlal_n_u16(vmull_n_u16(u,std::uint16_t(top)),v,std::uint16_t(bottom));
            return vmlal_n_u16(edges,s,std::uint16_t(scale));
        };
        vst1q_u32(dst,total(vget_low_u16(l),vget_low_u16(r),vget_low_u16(sum)));
        vst1q_u32(dst+4,total(vget_high_u16(l),vget_high_u16(r),vget_high_u16(sum)));
    };
#ifdef __APPLE__
    // Gather four adjacent vectors per scanline. Wide PNG and camera
    // rows often share cache-set indices. Consume the full 64-byte span
    // while it is hot, keeping all area weights and the alpha proof exact.
    for(;x+16<=width;x+=16){
        const auto* row=src+4*x;
        uint16x8_t lo[4]{},hi[4]{};
        for(unsigned j=1;j<end;++j){
            auto pixels=vld1q_u8_x4(row+j*stride);
            for(unsigned k=0;k<4;++k){
                auto v=pixels.val[k];
                if constexpr(CheckAlpha)all=vandq_u8(all,v);
                lo[k]=vaddw_u8(lo[k],vget_low_u8(v));
                hi[k]=vaddw_high_u8(hi[k],v);
            }
        }
        for(unsigned k=0;k<4;++k){
            auto a=vld1q_u8(row+16*k),b=vld1q_u8(row+end*stride+16*k);
            if constexpr(CheckAlpha)all=vandq_u8(all,vandq_u8(a,b));
            store(out+4*x+16*k,vget_low_u8(a),vget_low_u8(b),lo[k]);
            store(out+4*x+16*k+8,vget_high_u8(a),vget_high_u8(b),hi[k]);
        }
    }
#endif
    for(;x+4<=width;x+=4){
        const auto* row=src+4*x;
        auto first=vld1q_u8(row),last=vld1q_u8(row+end*stride);
        if constexpr(CheckAlpha)all=vandq_u8(all,vandq_u8(first,last));
        auto lo=vdupq_n_u16(0),hi=vdupq_n_u16(0);
        for(unsigned j=1;j<end;++j){
            auto v=vld1q_u8(row+j*stride);
            if constexpr(CheckAlpha)all=vandq_u8(all,v);
            lo=vaddw_u8(lo,vget_low_u8(v));
            hi=vaddw_u8(hi,vget_high_u8(v));
        }
        store(out+4*x,vget_low_u8(first),vget_low_u8(last),lo);
        store(out+4*x+8,vget_high_u8(first),vget_high_u8(last),hi);
    }
    if constexpr(CheckAlpha)if(vminvq_u32(vreinterpretq_u32_u8(all))<0xff000000u)return false;
    for(;x<width;++x){
        const auto* p=src+4*x;
        if constexpr(CheckAlpha)for(unsigned j=0;j<=end;++j)if(p[j*stride+3]!=255)return false;
        for(unsigned k=0;k<3;++k){
            unsigned v=p[k]*top+p[end*stride+k]*bottom;
            for(unsigned j=1;j<end;++j)v+=p[j*stride+k]*scale;
            out[4*x+k]=v;
        }
    }
    return true;
}

// Four 32-bit channels per source column. RGB accumulates colour * alpha
// before weighting. Alpha alone uses the same weights as opaque colour.
inline void vertical_alpha(const std::uint8_t* src,std::size_t stride,unsigned width,
                           unsigned end,unsigned top,unsigned bottom,unsigned scale,unsigned* out){
#ifdef __APPLE__
    merge_vertical_run<4>(src,stride,width,end,top,scale);
#endif

    unsigned x=0;
#ifdef __APPLE__
    // One contiguous cache line per scanline. Keep the interleaved layout
    // throughout the inner loop, including the fourth (alpha-only) sum.
    const uint8x16_t alphaIndex={3,3,3,16,7,7,7,16,11,11,11,16,15,15,15,16};
    const auto one=vreinterpretq_u8_u32(vdupq_n_u32(0x01000000u));
    auto product=[&](uint8x16_t p){
        const auto factors=vorrq_u8(vqtbl1q_u8(p,alphaIndex),one);
        return uint16x8x2_t{{vmull_u8(vget_low_u8(p),vget_low_u8(factors)),vmull_high_u8(p,factors)}};
    };
    for(;x+16<=width;x+=16){
        const auto* row=src+4*x;
        uint32x4_t sums[16]{};
        for(unsigned j=1;j<end;++j){
            const auto block=vld1q_u8_x4(row+j*stride);
            for(unsigned i=0;i<4;++i){
                auto p=product(block.val[i]);
                for(unsigned t=0;t<2;++t){
                    const auto k=i*4+2*t;
                    sums[k]=vaddw_u16(sums[k],vget_low_u16(p.val[t]));
                    sums[k+1]=vaddw_high_u16(sums[k+1],p.val[t]);
                }
            }
        }
        for(unsigned i=0;i<4;++i){
            auto a=product(vld1q_u8(row+16*i)),b=product(vld1q_u8(row+end*stride+16*i));
            for(unsigned t=0;t<2;++t){
                const auto k=i*4+2*t;
                auto l=vmlal_n_u16(vmull_n_u16(vget_low_u16(a.val[t]),std::uint16_t(top)),
                                   vget_low_u16(b.val[t]),std::uint16_t(bottom));
                auto h=vmlal_n_u16(vmull_n_u16(vget_high_u16(a.val[t]),std::uint16_t(top)),
                                   vget_high_u16(b.val[t]),std::uint16_t(bottom));
                vst1q_u32(out+4*(x+k),vmlaq_n_u32(l,sums[k],scale));
                vst1q_u32(out+4*(x+k+1),vmlaq_n_u32(h,sums[k+1],scale));
            }
        }
    }
#endif
    for(;x+8<=width;x+=8){
        uint32x4x4_t lo{},hi{};
        // Interior rows share the same area weight. Widen byte products
        // before summing and apply that factor once per column.
        for(unsigned j=1;j<end;++j){
            const auto p=vld4_u8(src+j*stride+4*x);
            for(unsigned k=0;k<4;++k){
                auto v=k==3?vmovl_u8(p.val[3]):vmull_u8(p.val[k],p.val[3]);
                lo.val[k]=vaddw_u16(lo.val[k],vget_low_u16(v));
                hi.val[k]=vaddw_u16(hi.val[k],vget_high_u16(v));
            }
        }
        const auto first=vld4_u8(src+4*x),last=vld4_u8(src+end*stride+4*x);
        for(unsigned k=0;k<4;++k){
            auto a=k==3?vmovl_u8(first.val[3]):vmull_u8(first.val[k],first.val[3]);
            auto b=k==3?vmovl_u8(last.val[3]):vmull_u8(last.val[k],last.val[3]);
            auto l=vmlal_n_u16(vmull_n_u16(vget_low_u16(a),std::uint16_t(top)),vget_low_u16(b),std::uint16_t(bottom));
            auto h=vmlal_n_u16(vmull_n_u16(vget_high_u16(a),std::uint16_t(top)),vget_high_u16(b),std::uint16_t(bottom));
            lo.val[k]=vmlaq_n_u32(l,lo.val[k],scale);
            hi.val[k]=vmlaq_n_u32(h,hi.val[k],scale);
        }
        vst4q_u32(out+4*x,lo);
        vst4q_u32(out+4*x+16,hi);
    }
    for(;x<width;++x){
        auto* dst=out+4*x;
        dst[0]=dst[1]=dst[2]=dst[3]=0;
        for(unsigned j=0;j<=end;++j){
            const auto* p=src+j*stride+4*x;
            const auto w=(!j?top:j==end?bottom:scale)*p[3];
            for(unsigned k=0;k<3;++k)dst[k]+=w*p[k];
            dst[3]+=w;
        }
    }
}

// Eight adjacent columns at a time. At most 256 whole rows contribute
// to a 16-bit partial sum. A weighted column fits 32 bits (255 * height).
template<unsigned Step>
inline void vertical_sums(const std::uint8_t* src,std::size_t stride,unsigned width,
                          unsigned end,unsigned top,unsigned bottom,unsigned scale,unsigned* out){
    if constexpr(Step==4){
        vertical_bgra<false>(src,stride,width,end,top,bottom,scale,out);
        return;
    }

#ifdef __APPLE__
    if constexpr(Step==3)merge_vertical_run<3>(src,stride,width,end,top,scale);
#endif
    auto load=[](const std::uint8_t* p){
        if constexpr(Step==3)return vld3_u8(p);
        else return vld4_u8(p);
    };
    unsigned x=0;
    for(;x+8<=width;x+=8){
        const auto* row=src+x*Step;
        auto first=load(row),last=load(row+end*stride);
        uint16x8_t sum[3]={vdupq_n_u16(0),vdupq_n_u16(0),vdupq_n_u16(0)};
        for(unsigned j=1;j<end;++j){
            auto v=load(row+j*stride);
            for(unsigned k=0;k<3;++k)sum[k]=vaddw_u8(sum[k],v.val[k]);
        }
        uint32x4x4_t lo{},hi{};
        for(unsigned k=0;k<3;++k){
            auto l=vmovl_u8(first.val[k]),r=vmovl_u8(last.val[k]);
            auto total=[&](uint16x4_t a,uint16x4_t b,uint16x4_t c){
                auto ends=vmlal_n_u16(vmull_n_u16(a,std::uint16_t(top)),b,std::uint16_t(bottom));
                return vmlal_n_u16(ends,c,std::uint16_t(scale));
            };
            lo.val[k]=total(vget_low_u16(l),vget_low_u16(r),vget_low_u16(sum[k]));
            hi.val[k]=total(vget_high_u16(l),vget_high_u16(r),vget_high_u16(sum[k]));
        }
        vst4q_u32(out+4*x,lo);
        vst4q_u32(out+4*x+16,hi);
    }
    for(;x<width;++x)for(unsigned k=0;k<3;++k){
        auto p=src+x*Step+k;
        unsigned v=p[0]*top+p[end*stride]*bottom;
        for(unsigned j=1;j<end;++j)v+=p[j*stride]*scale;
        out[4*x+k]=v;
    }
}

template<bool Alpha>
inline uint32x4_t weighted_span(const std::uint8_t* row,unsigned first,unsigned last,
                               unsigned left,unsigned right,unsigned scale) noexcept{
    auto term=[&](unsigned x){
        std::uint32_t bits;
        std::memcpy(&bits,row+x*4,4);
        auto bytes=vreinterpret_u8_u32(vdup_n_u32(bits));
        auto values=vget_low_u16(vmovl_u8(bytes));
        if constexpr(Alpha){
            // Each channel times A. Lane 3 carries A itself.
            return vmull_n_u16(vset_lane_u16(1,values,3),std::uint16_t(bits>>24));
        }
        return vmovl_u16(values);
    };
    auto v=vmulq_n_u32(term(first),left);
    if(first!=last){
        v=vmlaq_n_u32(v,term(last),right);
        if(first+1<last){
            auto sum=vdupq_n_u32(0);
            unsigned i=first+1;
            // Combine four contiguous pixels per load. In the alpha
            // variant the fourth lane contributes A rather than A*A.
            for(;i+4<=last;i+=4){
                auto block=vld1q_u8(row+i*4);
                uint16x8_t lo,hi;
                if constexpr(Alpha){
                    static constexpr std::uint8_t indices[]={3,3,3,3,7,7,7,7,11,11,11,11,15,15,15,15};
                    auto a=vqtbl1q_u8(block,vld1q_u8(indices));
                    auto rgb1=vreinterpretq_u8_u32(vorrq_u32(vandq_u32(vreinterpretq_u32_u8(block),
                        vdupq_n_u32(0xffffff)),vdupq_n_u32(0x1000000)));
                    lo=vmull_u8(vget_low_u8(rgb1),vget_low_u8(a));
                    hi=vmull_u8(vget_high_u8(rgb1),vget_high_u8(a));
                }else{
                    lo=vmovl_u8(vget_low_u8(block));hi=vmovl_u8(vget_high_u8(block));
                }
                sum=vaddw_u16(sum,vget_low_u16(lo));
                sum=vaddw_u16(sum,vget_high_u16(lo));
                sum=vaddw_u16(sum,vget_low_u16(hi));
                sum=vaddw_u16(sum,vget_high_u16(hi));
            }
            for(;i<last;++i)sum=vaddq_u32(sum,term(i));
            v=vmlaq_n_u32(v,sum,scale);
        }
    }
    return v;
}
// Integrate only full interior pixels. Boundary weights remain exact in the
// caller. Each component sum is bounded by 65536 * 255 * 255 < 2^32.
template<unsigned Step,bool Alpha>
inline unsigned accumulate_row(const std::uint8_t* row,unsigned x,unsigned end,unsigned* sum) noexcept{
    if(end<=x||end-x<8||decode_policy.scalar)return x;
    while(end-x>=16){
        uint8x16_t b,g,r,a;
        if constexpr(Step==4){
            const auto p=vld4q_u8(row+4*x);
            b=p.val[0];g=p.val[1];r=p.val[2];a=p.val[3];
        }else{
            static_assert(Step==3&&!Alpha);
            const auto p=vld3q_u8(row+3*x);
            b=p.val[0];g=p.val[1];r=p.val[2];
        }
        if constexpr(Alpha){
            auto weighted=[&](uint8x16_t v){
                auto lo=vmull_u8(vget_low_u8(v),vget_low_u8(a));
                auto hi=vmull_u8(vget_high_u8(v),vget_high_u8(a));
                return vaddvq_u32(vpadalq_u16(vpaddlq_u16(lo),hi));
            };
            sum[0]+=weighted(b);sum[1]+=weighted(g);sum[2]+=weighted(r);sum[3]+=vaddlvq_u8(a);
        }else{
            sum[0]+=vaddlvq_u8(b);sum[1]+=vaddlvq_u8(g);sum[2]+=vaddlvq_u8(r);
        }
        x+=16;
    }
    if(end-x>=8){
        uint8x8_t b,g,r,a;
        if constexpr(Step==4){
            auto p=vld4_u8(row+4*x);
            b=p.val[0];g=p.val[1];r=p.val[2];a=p.val[3];
        }else{
            auto p=vld3_u8(row+3*x);
            b=p.val[0];g=p.val[1];r=p.val[2];
        }
        if constexpr(Alpha){
            sum[0]+=vaddlvq_u16(vmull_u8(b,a));
            sum[1]+=vaddlvq_u16(vmull_u8(g,a));
            sum[2]+=vaddlvq_u16(vmull_u8(r,a));
            sum[3]+=vaddlv_u8(a);
        }else{
            sum[0]+=vaddlv_u8(b);sum[1]+=vaddlv_u8(g);sum[2]+=vaddlv_u8(r);
        }
        x+=8;
    }
    return x;
}
}
