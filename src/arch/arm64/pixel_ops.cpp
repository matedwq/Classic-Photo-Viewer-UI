#include <array>
#include "neon.hpp"
#include "pixel_scalar.hpp"
#include "decode_policy.hpp"

#ifdef _WIN32
namespace cpv { bool arm_has_dotprod() noexcept; }
#endif
namespace cpv::pixel_ops {
const Features& features() noexcept{
    // Both supported native ABIs require Advanced SIMD.
#ifdef _WIN32
    static const Features neon{false,false,false,false,false,false,false,true,false,arm_has_dotprod()};
#elif defined(__ARM_FEATURE_DOTPROD)
    static constexpr Features neon{false,false,false,false,false,false,false,true,false,true};
#else
    static constexpr Features neon{false,false,false,false,false,false,false,true};
#endif
    static constexpr Features fallback{};
    return decode_policy.scalar?fallback:neon;
}
Isa best() noexcept{return features().neon?Isa::neon:Isa::scalar;}

void expand_mono(const std::uint8_t* src,std::uint8_t* dst,std::size_t n) noexcept{
    std::size_t x=0;
    if(features().neon){
        static constexpr std::uint8_t bits[]{128,64,32,16,8,4,2,1};
        auto mask=vld1_u8(bits);
        for(;x+8<=n;x+=8){
            auto b=vtst_u8(vdup_n_u8(src[x/8]),mask);
            uint8x8x4_t pixels;
            pixels.val[0]=pixels.val[1]=pixels.val[2]=b;
            pixels.val[3]=vdup_n_u8(255);
            vst4_u8(dst+4*x,pixels);
        }
    }
    for(;x<n;++x){
        dst[4*x]=dst[4*x+1]=dst[4*x+2]=(src[x/8]&(128u>>(x%8)))?255:0;
        dst[4*x+3]=255;
    }
}
void expand24(const std::uint8_t* src,std::uint8_t* dst,std::size_t n,bool rgb) noexcept{
    if(features().neon){
        uint8x16x4_t out;
        out.val[3]=vdupq_n_u8(255);
        for(;n>=16;src+=48,dst+=64,n-=16){
            auto channels=vld3q_u8(src);
            out.val[0]=channels.val[rgb?2:0];
            out.val[1]=channels.val[1];
            out.val[2]=channels.val[rgb?0:2];
            vst4q_u8(dst,out);
        }
    }
    for(;n;--n,src+=3,dst+=4){
        dst[0]=src[rgb?2:0];dst[1]=src[1];dst[2]=src[rgb?0:2];dst[3]=255;
    }
}
namespace {
// Reconstruct PNG Sub using a parallel prefix sum. Rotate the last
// reconstructed pixel into the next block, including the 3/6 byte cases.
template<int Step>
std::size_t sub(const std::uint8_t* src,std::uint8_t* dst,std::size_t n){
    const auto zero=vdupq_n_u8(0);
    // Form each block's prefix independently. Only the final add and
    // table lookup depend on the preceding block (even for RGB triples).
    static constexpr auto repeat=[]{
        std::array<std::uint8_t,16> index{};
        for(int i=0;i<16;++i)index[i]=16-Step+i%Step;
        return index;
    }();
    const auto lanes=vld1q_u8(repeat.data());
    auto carry=zero;
    std::size_t x=0;
    // Compute four independent local prefix sums before applying the
    // inter-vector carries. For RGBA an entire block is 16 pixels.
    if constexpr(Step==4) {
        auto local=[&](std::size_t pos){
            auto v=vld1q_u8(src+pos);
            v=vaddq_u8(v,vextq_u8(zero,v,12));
            return vaddq_u8(v,vextq_u8(zero,v,8));
        };
        for(;x+64<=n;x+=64){
            auto a=local(x),b=local(x+16),c=local(x+32),d=local(x+48);
            auto ab=vqtbl1q_u8(vaddq_u8(a,b),lanes);
            auto cd=vqtbl1q_u8(vaddq_u8(c,d),lanes);
            auto half=vaddq_u8(carry,ab);
            b=vaddq_u8(b,vaddq_u8(carry,vqtbl1q_u8(a,lanes)));
            d=vaddq_u8(d,vaddq_u8(half,vqtbl1q_u8(c,lanes)));
            a=vaddq_u8(a,carry);
            c=vaddq_u8(c,half);
            carry=vaddq_u8(half,cd);
            vst1q_u8(dst+x,a);vst1q_u8(dst+x+16,b);
            vst1q_u8(dst+x+32,c);vst1q_u8(dst+x+48,d);
        }
    }
    for(;x+16<=n;x+=16){
        auto a=vld1q_u8(src+x);
        a=vaddq_u8(a,vextq_u8(zero,a,16-Step));
        if constexpr(Step*2<16)a=vaddq_u8(a,vextq_u8(zero,a,16-2*Step));
        if constexpr(Step*4<16)a=vaddq_u8(a,vextq_u8(zero,a,16-4*Step));
        if constexpr(Step*8<16)a=vaddq_u8(a,vextq_u8(zero,a,16-8*Step));
        // For complete pixels the last local prefix is independent
        // of the previous vector. Only one add stays on the carry chain.
        if constexpr(16%Step==0){
            const auto delta=vqtbl1q_u8(a,lanes);
            a=vaddq_u8(a,carry);
            carry=vaddq_u8(carry,delta);
        }else{
            a=vaddq_u8(a,carry);
            carry=vqtbl1q_u8(a,lanes);
        }
        vst1q_u8(dst+x,a);
    }
    return x;
}
uint8x8_t composite(uint8x8_t channel,uint8x8_t alpha,unsigned background){
    auto product=vmull_u8(channel,alpha);
    if(background)product=vmlal_u8(product,vmvn_u8(alpha),vdup_n_u8(std::uint8_t(background)));
    // Divide by 255 with exact nearest-integer rounding.
    auto biased=vaddq_u16(product,vdupq_n_u16(128));
    return vshrn_n_u16(vaddq_u16(biased,vshrq_n_u16(biased,8)),8);
}
}
// Preserve the native RGB(A) row for the next filter, but emit its BGRA
// surface in the same pass. For RGB each vector consumes 12 of 16 bytes.
// The four lookahead bytes are inside the row and are overwritten below.
template<unsigned step,bool keep=true>
static void png_sub(const std::uint8_t* src,std::uint8_t* row,std::uint8_t* dst,std::size_t n){
    constexpr unsigned stride=step*4;
    constexpr auto repeat=[]{
        std::array<std::uint8_t,16> index{};
        for(unsigned i=0;i<16;++i)index[i]=std::uint8_t(stride-step+i%step);
        return index;
    }();
    constexpr auto exchange=[]{
        std::array<std::uint8_t,16> index{};
        for(unsigned i=0;i<16;i+=4){
            index[i]=std::uint8_t(i/4*step+2);index[i+1]=index[i]-1;
            index[i+2]=index[i]-2;index[i+3]=step==4?std::uint8_t(i+3):255;
        }
        return index;
    }();
    const auto lanes=vld1q_u8(repeat.data()),order=vld1q_u8(exchange.data());
    auto carry=vdupq_n_u8(0);
    const auto zero=carry;
    std::size_t x=0;
    // Compute four independent local prefix sums before applying the
    // inter-vector carries. For RGBA an entire block is 16 pixels.
    {
        // At three bytes per pixel each lane group consumes twelve
        // bytes. Keep four readable bytes for the final unaligned load.
        constexpr std::size_t span=4*stride;
        auto write=[&](std::uint8_t* d,uint8x16_t q){
            auto pixels=vqtbl1q_u8(q,order);
            if constexpr(step==3)pixels=vorrq_u8(pixels,vreinterpretq_u8_u32(vdupq_n_u32(0xff000000u)));
            vst1q_u8(d,pixels);
        };
        auto local=[&](std::size_t pos){
            auto v=vld1q_u8(src+pos);
            v=vaddq_u8(v,vextq_u8(zero,v,16-step));
            return vaddq_u8(v,vextq_u8(zero,v,16-2*step));
        };
        for(;x+span+16-stride<=n;x+=span,dst+=64){
            auto a=local(x),b=local(x+stride),c=local(x+2*stride),d=local(x+3*stride);
            auto ab=vqtbl1q_u8(vaddq_u8(a,b),lanes);
            auto cd=vqtbl1q_u8(vaddq_u8(c,d),lanes);
            auto half=vaddq_u8(carry,ab);
            b=vaddq_u8(b,vaddq_u8(carry,vqtbl1q_u8(a,lanes)));
            d=vaddq_u8(d,vaddq_u8(half,vqtbl1q_u8(c,lanes)));
            a=vaddq_u8(a,carry);
            c=vaddq_u8(c,half);
            carry=vaddq_u8(half,cd);
            if constexpr(keep){
                vst1q_u8(row+x,a);vst1q_u8(row+x+stride,b);
                vst1q_u8(row+x+2*stride,c);vst1q_u8(row+x+3*stride,d);
            }
            write(dst,a);write(dst+16,b);
            write(dst+32,c);write(dst+48,d);
        }
    }
    for(;x+16<=n;x+=stride,dst+=16){
        auto a=vld1q_u8(src+x);
        a=vaddq_u8(a,vextq_u8(zero,a,16-step));
        a=vaddq_u8(a,vextq_u8(zero,a,16-2*step));
        a=vaddq_u8(a,carry);
        carry=vqtbl1q_u8(a,lanes);
        if constexpr(keep)vst1q_u8(row+x,a);
        auto pixels=vqtbl1q_u8(a,order);
        if constexpr(step==3)pixels=vorrq_u8(pixels,vreinterpretq_u8_u32(vdupq_n_u32(0xff000000u)));
        vst1q_u8(dst,pixels);
    }
    if constexpr(!keep){
        // The final one to three pixels may follow an unaligned row.
        std::uint8_t tail[16];
        vst1q_u8(tail,carry);
        for(;x<n;x+=4,dst+=4){
            for(unsigned c=0;c<4;++c)tail[c]+=src[x+c];
            dst[0]=tail[2];dst[1]=tail[1];dst[2]=tail[0];dst[3]=tail[3];
        }
        return;
    }
    for(;x<n;x+=step,dst+=4){
        for(unsigned c=0;c<step;++c)row[x+c]=std::uint8_t(src[x+c]+(x?row[x+c-step]:0));
        dst[0]=row[x+2];dst[1]=row[x+1];dst[2]=row[x];dst[3]=step==4?row[x+3]:255;
    }
}
void png_sub_bgra(const std::uint8_t* src,std::uint8_t* row,std::uint8_t* dst,std::size_t n,unsigned step) noexcept{
    if(step==4&&!row)png_sub<4,false>(src,row,dst,n);
    else if(step==4)png_sub<4>(src,row,dst,n);
    else png_sub<3>(src,row,dst,n);
}
void sub_filter(const std::uint8_t* src,std::uint8_t* dst,std::size_t n,unsigned step) noexcept{
    std::size_t x=0;
    if(features().neon)switch(step){
    case 1:x=sub<1>(src,dst,n);break;
    case 2:x=sub<2>(src,dst,n);break;
    case 3:x=sub<3>(src,dst,n);break;
    case 4:x=sub<4>(src,dst,n);break;
    case 6:x=sub<6>(src,dst,n);break;
    case 8:x=sub<8>(src,dst,n);break;
    }
    for(;x<n;++x)dst[x]=std::uint8_t(src[x]+(x>=step?dst[x-step]:0));
}
void convert(const std::uint8_t* src,std::uint8_t* dst,std::size_t n,Op op,Isa isa) noexcept{
    if(isa==Isa::neon&&features().neon){
#ifdef __APPLE__
        if(op==Op::premultiply||op==Op::swap_rb){
            // Stay interleaved. A pixel's alpha scales its BGR channels
            // and the fourth multiplier is 255, preserving alpha exactly.
            constexpr std::uint8_t aa[]={3,3,3,3,7,7,7,7,11,11,11,11,15,15,15,15};
            constexpr std::uint8_t rb[]={2,1,0,3,6,5,4,7,10,9,8,11,14,13,12,15};
            const auto swap=vld1q_u8(rb),indices=vld1q_u8(aa);
            const auto mask=vreinterpretq_u8_u32(vdupq_n_u32(0xff000000u));
            auto scale=[&](uint8x16_t v){
                const auto a=vorrq_u8(mask,vqtbl1q_u8(v,indices));
                return vcombine_u8(composite(vget_low_u8(v),vget_low_u8(a),0),
                                   composite(vget_high_u8(v),vget_high_u8(a),0));
            };
            for(;n>=16;n-=16,src+=64,dst+=64){
                const auto a=vld1q_u8(src),b=vld1q_u8(src+16),c=vld1q_u8(src+32),d=vld1q_u8(src+48);
                if(op==Op::swap_rb){
                    vst1q_u8(dst,vqtbl1q_u8(a,swap));vst1q_u8(dst+16,vqtbl1q_u8(b,swap));
                    vst1q_u8(dst+32,vqtbl1q_u8(c,swap));vst1q_u8(dst+48,vqtbl1q_u8(d,swap));
                }else{
                    const auto all=vandq_u8(vandq_u8(a,b),vandq_u8(c,d));
                    if(vminvq_u32(vreinterpretq_u32_u8(all))>=0xff000000u){
                        if(src==dst)continue;
                        vst1q_u8(dst,a);vst1q_u8(dst+16,b);vst1q_u8(dst+32,c);vst1q_u8(dst+48,d);
                    }else{
                        vst1q_u8(dst,scale(a));vst1q_u8(dst+16,scale(b));
                        vst1q_u8(dst+32,scale(c));vst1q_u8(dst+48,scale(d));
                    }
                }
            }
            return scalar(src,dst,n,op);
        }
#endif
        constexpr unsigned bg[]={249,243,238};
        for(;n>=16;n-=16,src+=64,dst+=64){
            auto p=vld4q_u8(src);
            if(op==Op::swap_rb){
                auto r=p.val[0];p.val[0]=p.val[2];p.val[2]=r;
            }else if(vminvq_u8(p.val[3])!=255){
                for(unsigned i=0;i<3;++i){
                    auto base=op==Op::white_canvas?bg[i]:0;
                    p.val[i]=vcombine_u8(composite(vget_low_u8(p.val[i]),vget_low_u8(p.val[3]),base),
                                         composite(vget_high_u8(p.val[i]),vget_high_u8(p.val[3]),base));
                }
                if(op!=Op::premultiply)p.val[3]=vdupq_n_u8(255);
            }
            vst4q_u8(dst,p);
        }
    }
    scalar(src,dst,n,op);
}
}
