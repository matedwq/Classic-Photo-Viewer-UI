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
    return vmaxvq_u32(high)==0?project<4>(c,a):project<8>(c,a);
}
}
namespace jpeg_color {
void neon_kernel(const std::uint8_t* y,const std::uint8_t* cb,const std::uint8_t* cr,std::uint8_t* dst,std::size_t n){
    for(;n>=8;n-=8,y+=8,cb+=8,cr+=8,dst+=32){
        int32x2_t blue[4],green[4],red[4];
        // Load the three rows once and widen without byte extraction.
        auto load=[](const std::uint8_t* p,short center,float64x2_t* out){
            auto a=vsubq_s16(vreinterpretq_s16_u16(vmovl_u8(vld1_u8(p))),vdupq_n_s16(center));
            auto half=[](int16x4_t lanes,float64x2_t* q){
                auto w=vmovl_s16(lanes);
                q[0]=vcvtq_f64_s64(vmovl_s32(vget_low_s32(w)));
                q[1]=vcvtq_f64_s64(vmovl_s32(vget_high_s32(w)));
            };
            half(vget_low_s16(a),out);
            half(vget_high_s16(a),out+2);
        };
        float64x2_t luminance[4],urow[4],vrow[4];
        load(y,0,luminance);load(cb,128,urow);load(cr,128,vrow);
        for(int i=0;i<4;++i){
            auto l=luminance[i],u=urow[i],v=vrow[i];
            blue[i]=rounded(vaddq_f64(l,vmulq_n_f64(u,1.772)));
            green[i]=rounded(vsubq_f64(vsubq_f64(l,vmulq_n_f64(u,.344136)),vmulq_n_f64(v,.714136)));
            red[i]=rounded(vaddq_f64(l,vmulq_n_f64(v,1.402)));
        }
        auto channel=[](const int32x2_t* p){return pack(vcombine_s32(p[0],p[1]),vcombine_s32(p[2],p[3]));};
        uint8x8x4_t out;
        out.val[0]=channel(blue);out.val[1]=channel(green);out.val[2]=channel(red);out.val[3]=vdup_n_u8(255);
        vst4_u8(dst,out);
    }
    scalar(y,cb,cr,dst,n);
}
}
}
