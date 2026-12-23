#pragma once
#include "neon.hpp"
#include "../../decode_policy.hpp"

namespace cpv::pixel_ops {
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
