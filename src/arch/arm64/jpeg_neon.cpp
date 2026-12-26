#include "neon.hpp"
#include "jpeg_color.hpp"
#include "jpeg_idct.hpp"
#include <cstring>

// Process independent lanes in the scalar evaluation order. Keep the two
// multiplies in green separate and round ties away from zero like lround.
namespace cpv {
namespace {
int32x2_t rounded(float64x2_t v){
    return vqmovn_s64(vcvtaq_s64_f64(v));
}
uint8x8_t pack(int32x4_t a,int32x4_t b){
    return vqmovun_s16(vcombine_s16(vqmovn_s32(a),vqmovn_s32(b)));
}
}
namespace jpeg_idct {
template<int N>
static Samples project(const Block& c,const Basis& a){
    float64x2_t tmp[8][4];
    const auto zero=vdupq_n_f64(0.);
    for(int v=0;v<N;++v){
        float64x2_t sum[]={zero,zero,zero,zero};
        for(int u=0;u<N;++u){
            auto q=vdupq_n_f64(double(c[8*v+u]));
            for(int j=0;j<4;++j)
                sum[j]=vaddq_f64(sum[j],vmulq_f64(vld1q_f64(a[u].data()+j*2),q));
        }
        for(int j=0;j<4;++j)tmp[v][j]=sum[j];
    }
    Samples out{};
    for(int y=0;y<8;++y){
        float64x2_t sum[]={zero,zero,zero,zero};
        for(int v=0;v<N;++v){
            auto q=vdupq_n_f64(a[v][y]);
            for(int j=0;j<4;++j)sum[j]=vaddq_f64(sum[j],vmulq_f64(q,tmp[v][j]));
        }
        auto pair=[&](int j){return rounded(vaddq_f64(vdupq_n_f64(128.),vmulq_n_f64(sum[j],.25)));};
        vst1_u8(out.data()+8*y,pack(vcombine_s32(pair(0),pair(1)),vcombine_s32(pair(2),pair(3))));
    }
    return out;
}
Samples neon_kernel(const Block& c,const Basis& a){
    auto high=vdupq_n_u32(0);
    for(unsigned row=0;row<8;++row){
        auto p=c.data()+row*8;
        high=vorrq_u32(high,vreinterpretq_u32_s32(vld1q_s32(p+4)));
        if(row>=4)high=vorrq_u32(high,vreinterpretq_u32_s32(vld1q_s32(p)));
    }
    if(vmaxvq_u32(high))return project<8>(c,a);
    // Sparse low-frequency blocks are common in chroma planes. Remove
    // only zero products, keeping every remaining FP64 operation in order.
    auto mid=vorrq_s32(vld1q_s32(c.data()+16),vld1q_s32(c.data()+24));
    auto edge=vorr_s32(vld1_s32(c.data()+2),vld1_s32(c.data()+10));
    mid=vorrq_s32(mid,vcombine_s32(edge,edge));
    return vmaxvq_u32(vreinterpretq_u32_s32(mid))?project<4>(c,a):project<2>(c,a);
}
}
namespace jpeg_color {
void neon_kernel(const std::uint8_t* y,const std::uint8_t* cb,const std::uint8_t* cr,std::uint8_t* dst,std::size_t n){
    for(;n>=8;n-=8,y+=8,cb+=8,cr+=8,dst+=32){
        // Compute chroma offsets before adding integer luma. The Q13
        // blue bias lies in [4124,4143], the intersection of all 256
        // rounding intervals, including both ties at Cb = +/-125.
        const auto center=vdupq_n_s16(128);
        const auto u=vsubq_s16(vreinterpretq_s16_u16(vmovl_u8(vld1_u8(cb))),center);
        const auto v=vsubq_s16(vreinterpretq_s16_u16(vmovl_u8(vld1_u8(cr))),center);
        const auto ties=vandq_u16(vceqq_s16(vabsq_s16(u),vdupq_n_s16(50)),
                                  vceqq_s16(u,vnegq_s16(v)));
        // The two exact green half ties depend on the intermediate FP64
        // rounding of the original formula, including its luma value.
        if(vmaxvq_u16(ties)){scalar(y,cb,cr,dst,8);continue;}
        const auto l=vreinterpretq_s16_u16(vmovl_u8(vld1_u8(y)));
        auto blue=[](int16x4_t a){
            return vshrn_n_s32(vmlal_n_s16(vdupq_n_s32(4130),a,14516),13);
        };
        auto red=[](int16x4_t b){
            return vrshrn_n_s32(vmull_n_s16(b,11485),13);
        };
        auto green=[](int16x4_t a,int16x4_t b){
            auto delta=vmulq_n_s32(vmovl_s16(a),-1443411);
            delta=vmlsq_n_s32(delta,vmovl_s16(b),2995303);
            return vmovn_s32(vrshrq_n_s32(delta,22));
        };
        auto emit=[&](int16x4_t lo,int16x4_t hi){
            return vqmovun_s16(vaddq_s16(l,vcombine_s16(lo,hi)));
        };
        uint8x8x4_t out;
        out.val[0]=emit(blue(vget_low_s16(u)),blue(vget_high_s16(u)));
        out.val[1]=emit(green(vget_low_s16(u),vget_low_s16(v)),green(vget_high_s16(u),vget_high_s16(v)));
        out.val[2]=emit(red(vget_low_s16(v)),red(vget_high_s16(v)));
        out.val[3]=vdup_n_u8(255);
        vst4_u8(dst,out);
    }
    scalar(y,cb,cr,dst,n);
}
}
}
