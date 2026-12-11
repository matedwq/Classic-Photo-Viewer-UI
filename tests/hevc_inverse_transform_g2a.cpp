#include "hevc_inverse_transform.hpp"
#include <algorithm>
#include <stdexcept>
namespace cpv {
namespace {
// H.265 integer transform constants, compressed by cosine symmetry.
// A zero-frequency basis is 64; nonzero-frequency basis uses phase k*pi/64.
constexpr int quarter[33]={90,90,90,90,89,88,87,85,83,82,80,78,75,73,70,67,64,61,57,54,50,46,43,38,36,31,25,22,18,13,9,4,0};
constexpr int sine[4][4]={{29,55,74,84},{74,74,0,-74},{84,-29,-74,55},{55,-84,74,-29}};
constexpr int basis(unsigned n,unsigned k,unsigned x,bool dst){
    if(dst)return sine[k][x];
    if(!k)return 64;
    unsigned p=((2*x+1)*k*(32/n))%128;
    if(p>64)p=128-p;
    return p>32?-quarter[64-p]:quarter[p];
}
int rounded(std::int64_t v,unsigned shift){
    const auto d=std::int64_t(1)<<shift;
    v+=d/2;
    const auto q=v>=0?v/d:-((-v+d-1)/d);
    return int(std::clamp<std::int64_t>(q,-32768,32767));
}
}
std::vector<int> hevc_inverse_transform(std::span<const int> in,unsigned log,unsigned depth,bool dst){
    if(log<2||log>5||(depth!=8&&depth!=10)||(dst&&log!=2))
        throw std::runtime_error("HEVC inverse transform configuration");
    const unsigned n=1u<<log;
    if(in.size()!=n*n||std::any_of(in.begin(),in.end(),[](int x){return x< -32768||x>32767;}))
        throw std::runtime_error("HEVC inverse transform input");
    std::vector<int> out(n*n);
    // DCT DC-only shortcut follows the same two clipped rounding stages.
    if(!dst&&std::all_of(in.begin()+1,in.end(),[](int x){return x==0;})){
        std::fill(out.begin(),out.end(),rounded(64LL*rounded(64LL*in[0],7),20-depth));
        return out;
    }
    std::array<int,1024> tmp{};
    std::array<int,1024> matrix{};
    for(unsigned k=0;k<n;++k)for(unsigned x=0;x<n;++x)matrix[k*n+x]=basis(n,k,x,dst);
    // First vertical transform, then horizontal; both stages clip to int16.
    for(unsigned x=0;x<n;++x)for(unsigned y=0;y<n;++y){
        std::int64_t sum=0;
        for(unsigned k=0;k<n;++k)sum+=std::int64_t(matrix[k*n+y])*in[k*n+x];
        tmp[y*n+x]=rounded(sum,7);
    }
    for(unsigned y=0;y<n;++y)for(unsigned x=0;x<n;++x){
        std::int64_t sum=0;
        for(unsigned k=0;k<n;++k)sum+=std::int64_t(matrix[k*n+x])*tmp[y*n+k];
        out[y*n+x]=rounded(sum,20-depth);
    }
    return out;
}
}
