#pragma once
#include "neon.hpp"
#include <cstring>
#include "../../decode_policy.hpp"

namespace cpv::pixel_ops {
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
            auto sum=term(first+1);
            for(auto i=first+2;i<last;++i)sum=vaddq_u32(sum,term(i));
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
