#include "av1_inverse_transform.hpp"
#include <algorithm>
#include <stdexcept>
namespace cpv {
namespace {
using Vec=std::array<std::int64_t,4>;
enum class Axis {dct,adst,flip,identity,wht};
constexpr Axis D=Axis::dct,A=Axis::adst,F=Axis::flip,I=Axis::identity,W=Axis::wht;
constexpr Axis vertical[]={D,A,D,A,F,D,F,A,F,I,D,I,A,I,F,I};
constexpr Axis horizontal[]={D,D,A,A,D,F,F,F,A,I,I,D,I,A,I,F};
constexpr std::int64_t rnd(std::int64_t x,unsigned n){
    // C++23 signed right shift is arithmetic (floor), including negatives.
    return (x+(std::int64_t{1}<<(n-1)))>>n;
}
constexpr std::int64_t clamp_bits(std::int64_t x,unsigned n){
    const auto l=std::int64_t{1}<<(n-1);
    return std::clamp(x,-l,l-1);
}
// AV1 specification 7.13: staged integer rotations, not a floating DCT.
Vec apply(Vec v,Axis a,unsigned bits,unsigned shift){
    if(a==W){
        auto p=v[0]>>shift,q=v[1]>>shift,r=v[2]>>shift,s=v[3]>>shift;
        p+=q;r-=s;const auto e=(p-r)>>1;
        s=e-s;q=e-q;
        return {p-s,s,q,r+q};
    }
    if(a==I){
        for(auto& x:v)x=rnd(x*5793,12);
        return v;
    }
    if(a==D){
        const auto x=rnd((v[0]+v[2])*2896,12);
        const auto y=rnd((v[0]-v[2])*2896,12);
        const auto z=rnd(v[1]*1567-v[3]*3784,12);
        const auto w=rnd(v[1]*3784+v[3]*1567,12);
        return {clamp_bits(x+w,bits),clamp_bits(y+z,bits),
                clamp_bits(y-z,bits),clamp_bits(x-w,bits)};
    }
    const auto p=1321*v[0]+3803*v[2]+2482*v[3];
    const auto q=2482*v[0]-1321*v[2]-3803*v[3];
    const auto r=3344*v[1];
    Vec out{rnd(p+r,12),rnd(q+r,12),
            rnd(3344*(v[0]-v[2]+v[3]),12),rnd(p+q-r,12)};
    if(a==F)std::reverse(out.begin(),out.end());
    return out;
}
// Eight-point integer transforms, staged rotations and butterflies.
// Use wide intermediates for the normative fixed-point constants.
using Vec8=std::array<std::int64_t,8>;
Vec8 apply8(const Vec8& v,Axis a,unsigned bits){
    auto clip=[&](std::int64_t x){return clamp_bits(x,bits);};
    auto rot=[](std::int64_t x,std::int64_t y,int c,int d){
        return std::array<std::int64_t,2>{rnd(c*x+d*y,12),rnd(d*x-c*y,12)};
    };
    if(a==I){
        Vec8 out{};for(unsigned i=0;i<8;++i)out[i]=2*v[i];return out;
    }
    if(a==D){
        const auto e=apply({v[0],v[2],v[4],v[6]},D,bits,0);
        const auto x=rot(v[1],-v[7],799,4017);
        const auto y=rot(v[5],-v[3],3406,2276);
        const auto a0=clip(x[0]+y[0]),a1=clip(x[0]-y[0]);
        const auto a2=clip(x[1]-y[1]),a3=clip(x[1]+y[1]);
        const auto m0=rnd((a2-a1)*2896,12),m1=rnd((a2+a1)*2896,12);
        const Vec odd{a3,m1,m0,a0};
        Vec8 out{};
        for(unsigned i=0;i<4;++i){out[i]=clip(e[i]+odd[i]);out[7-i]=clip(e[i]-odd[i]);}
        return out;
    }
    // ADST first stage pairs opposite frequency indices.
    const auto p=rot(v[7],v[0],4076,401);
    const auto q=rot(v[5],v[2],3612,1931);
    const auto r=rot(v[3],v[4],2598,3166);
    const auto t=rot(v[1],v[6],1189,3920);
    const Vec8 x{p[0],p[1],q[0],q[1],r[0],r[1],t[0],t[1]};
    Vec8 u{};
    for(unsigned i=0;i<4;++i){u[i]=clip(x[i]+x[i+4]);u[i+4]=clip(x[i]-x[i+4]);}
    const auto f=rot(u[4],u[5],3784,1567);
    const auto g=rot(u[7],-u[6],3784,1567);
    const auto a0=clip(u[0]-u[2]),a1=clip(u[1]-u[3]);
    const auto b0=clip(f[0]-g[0]),b1=clip(f[1]-g[1]);
    Vec8 out{clip(u[0]+u[2]),-clip(f[0]+g[0]),
             rnd((b0+b1)*2896,12),-rnd((a0+a1)*2896,12),
             rnd((a0-a1)*2896,12),-rnd((b0-b1)*2896,12),
             clip(f[1]+g[1]),-clip(u[1]+u[3])};
    if(a==F)std::reverse(out.begin(),out.end());
    return out;
}
void small_axis(Vec8& v,unsigned n,Axis a,unsigned bits){
    if(n==8){v=apply8(v,a,bits);return;}
    const auto r=apply({v[0],v[1],v[2],v[3]},a,bits,0);
    std::copy(r.begin(),r.end(),v.begin());
}
}
std::array<std::int32_t,16> av1_inverse_transform4(
    unsigned depth,unsigned size,unsigned type,bool lossless,
    std::span<const std::int32_t> c){
    if((depth!=8&&depth!=10&&depth!=12)||size!=0||type>15||
       (lossless&&type!=0)||c.size()!=16)
        throw std::runtime_error("AV1 inverse 4x4 parameters");
    const auto lim=std::int64_t{1}<<(depth+7);
    for(auto x:c)if(x< -lim||x>=lim)throw std::runtime_error("AV1 inverse coefficient range");
    const auto row_bits=depth+8,col_bits=std::max(depth+6,16u);
    std::array<Vec,4> rows{};
    for(unsigned y=0;y<4;++y){
        Vec v{};for(unsigned x=0;x<4;++x)v[x]=c[4*y+x];
        rows[y]=apply(v,lossless?W:horizontal[type],row_bits,lossless?2:0);
        for(auto& x:rows[y])x=clamp_bits(x,col_bits);
    }
    std::array<std::int32_t,16> out{};
    for(unsigned x=0;x<4;++x){
        Vec v{};for(unsigned y=0;y<4;++y)v[y]=rows[y][x];
        v=apply(v,lossless?W:vertical[type],col_bits,0);
        for(unsigned y=0;y<4;++y)
            out[4*y+x]=static_cast<std::int32_t>(lossless?v[y]:rnd(v[y],4));
    }
    return out;
}
void av1_inverse_transform8(unsigned depth,unsigned size,unsigned type,
                            std::span<const std::int32_t> c,
                            std::span<std::int32_t> out){
    if((depth!=8&&depth!=10&&depth!=12)||type>15||
       (size!=1&&size!=5&&size!=6))
        throw std::runtime_error("AV1 inverse small parameters");
    const unsigned w=size==5?4:8,h=size==6?4:8,n=w*h;
    if(c.size()!=n||out.size()!=n)throw std::runtime_error("AV1 inverse small extent");
    const auto lim=std::int64_t{1}<<(depth+7);
    for(auto x:c)if(x< -lim||x>=lim)throw std::runtime_error("AV1 inverse coefficient range");
    const auto rb=depth+8,cb=std::max(depth+6,16u);
    const bool rect=w!=h;
    std::array<Vec8,8> rows{};
    for(unsigned y=0;y<h;++y){
        Vec8 v{};
        for(unsigned x=0;x<w;++x)v[x]=rect?rnd(std::int64_t{c[y*w+x]}*2896,12):c[y*w+x];
        small_axis(v,w,horizontal[type],rb);
        for(unsigned x=0;x<w;++x)rows[y][x]=clamp_bits(rect?v[x]:rnd(v[x],1),cb);
    }
    for(unsigned x=0;x<w;++x){
        Vec8 v{};for(unsigned y=0;y<h;++y)v[y]=rows[y][x];
        small_axis(v,h,vertical[type],cb);
        for(unsigned y=0;y<h;++y)out[y*w+x]=static_cast<std::int32_t>(rnd(v[y],4));
    }
}
}
