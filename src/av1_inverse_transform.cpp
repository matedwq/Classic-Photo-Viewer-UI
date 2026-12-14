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
}
