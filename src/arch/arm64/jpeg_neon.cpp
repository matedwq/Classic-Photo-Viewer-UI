#include "neon.hpp"
#include "jpeg_color.hpp"
#include "jpeg_idct.hpp"
#include <cmath>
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
#if defined(__APPLE__)
// Fold the two reflected halves of the cosine matrix. Check the actual
// platform's FP64 constants once, before using the symmetry.
static bool mirrorBasis(const Basis& a){
    for(int u=0;u<8;++u)for(int x=0;x<4;++x){
        const double l=a[u][x],r=a[u][7-x];
        if(!(std::abs(l)<=1 && std::abs(r)<=1 &&
             std::abs(l-((u&1)?-r:r))<=0x1p-46))return false;
    }
    return true;
}

static Samples folded(const Block& c,const Basis& a){
    static const bool mirrors=mirrorBasis(basis());
    if(!mirrors||&a!=&basis())return project<8>(c,a);
    float64x2_t tmp[8][4];
    auto magnitude=vdupq_n_u32(0);
    for(int v=0;v<8;++v){
        const auto* row=c.data()+8*v;
        auto lo=vld1q_s32(row),hi=vld1q_s32(row+4);
        magnitude=vmaxq_u32(magnitude,vmaxq_u32(vreinterpretq_u32_s32(vabsq_s32(lo)),
                                                 vreinterpretq_u32_s32(vabsq_s32(hi))));
        auto reverse=[](float64x2_t q){return vextq_f64(q,q,1);};
        for(int j=0;j<2;++j){
            auto even=vmulq_n_f64(vld1q_f64(&a[0][2*j]),double(row[0]));
            auto odd=vmulq_n_f64(vld1q_f64(&a[1][2*j]),double(row[1]));
            for(int u=2;u<8;u+=2){
                even=vfmaq_n_f64(even,vld1q_f64(&a[u][2*j]),double(row[u]));
                odd=vfmaq_n_f64(odd,vld1q_f64(&a[u+1][2*j]),double(row[u+1]));
            }
            tmp[v][j]=vaddq_f64(even,odd);
            tmp[v][3-j]=reverse(vsubq_f64(even,odd));
        }
    }
    if(vmaxvq_u32(magnitude)>1u<<22)return project<8>(c,a);
    Samples out;
    auto distance=vdupq_n_f64(0.);
    for(int y=0;y<4;++y){
        int32x2_t top[4],bottom[4];
        for(int j=0;j<4;++j){
            auto even=vmulq_n_f64(tmp[0][j],a[0][y]);
            auto odd=vmulq_n_f64(tmp[1][j],a[1][y]);
            for(int v=2;v<8;v+=2){
                even=vfmaq_n_f64(even,tmp[v][j],a[v][y]);
                odd=vfmaq_n_f64(odd,tmp[v+1][j],a[v+1][y]);
            }
            auto convert=[&](float64x2_t s){
                auto z=vfmaq_n_f64(vdupq_n_f64(128.),s,0.25);
                distance=vmaxq_f64(distance,vabdq_f64(z,vrndnq_f64(z)));
                return rounded(z);
            };
            top[j]=convert(vaddq_f64(even,odd));
            bottom[j]=convert(vsubq_f64(even,odd));
        }
        auto emit=[&](int row,const int32x2_t* p){
            vst1_u8(out.data()+8*row,pack(vcombine_s32(p[0],p[1]),vcombine_s32(p[2],p[3])));
        };
        emit(y,top);
        emit(7-y,bottom);
    }
    // Absolute difference from the ordered transform: each of 64 terms
    // has at most two 2^-46 basis changes and fewer than 64 FP64 roundings
    // across the two paths. 64 * 2^22 / 4 * (2^-44 + 2^-46) < 2^-16.
    // Recompute any block whose output might straddle a rounding boundary.
    if(vmaxvq_f64(distance)>=0.5-0x1p-16)return project<8>(c,a);
    return out;
}
#endif
Samples neon_kernel(const Block& c,const Basis& a){
    // Detect blocks constant along an axis. Use the same ordered FP64
    // products as project<8>, omitting only zero coefficients. Horizontal
    // and vertical gradients then require just eight samples, not 64.
    auto lower=vdupq_n_u32(0),upper=lower,high=lower;
    for(unsigned row=1;row<8;++row){
        const auto* p=c.data()+row*8;
        const auto lo=vreinterpretq_u32_s32(vld1q_s32(p));
        lower=vorrq_u32(lower,lo);
        upper=vorrq_u32(upper,vreinterpretq_u32_s32(vld1q_s32(p+4)));
        if(row>=4)high=vorrq_u32(high,lo);
    }
    const auto rows=vorrq_u32(lower,upper);
    upper=vorrq_u32(upper,vreinterpretq_u32_s32(vld1q_s32(c.data()+4)));
    const auto columns=vorrq_u32(upper,vsetq_lane_u32(0,
        vorrq_u32(lower,vreinterpretq_u32_s32(vld1q_s32(c.data()))),0));
    const bool vertical=!vmaxvq_u32(columns);
    if(vertical||!vmaxvq_u32(rows)){
        float64x2_t sums[4]{};
        for(int k=0;k<8;++k){
            const auto value=double(c[vertical?8*k:k]);
            const auto factor=vertical?value*a[0][0]:value;
            for(int j=0;j<4;++j)
                sums[j]=vaddq_f64(sums[j],vmulq_n_f64(vld1q_f64(a[k].data()+2*j),factor));
        }
        auto sample=[&](int j){
            auto v=vertical?sums[j]:vmulq_n_f64(sums[j],a[0][0]);
            return rounded(vaddq_f64(vdupq_n_f64(128.),vmulq_n_f64(v,.25)));
        };
        auto line=pack(vcombine_s32(sample(0),sample(1)),vcombine_s32(sample(2),sample(3)));
        Samples result;
        if(vertical){
            std::uint8_t col[8];
            vst1_u8(col,line);
            for(unsigned y=0;y<8;++y)vst1_u8(result.data()+8*y,vdup_n_u8(col[y]));
        }else for(unsigned y=0;y<8;++y)vst1_u8(result.data()+8*y,line);
        return result;
    }
    if(vmaxvq_u32(vorrq_u32(high,upper))){
#if defined(__APPLE__)
        return folded(c,a);
#else
        return project<8>(c,a);
#endif
    }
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
