#include "av1_cfl_prediction.hpp"
#include <algorithm>
#include <stdexcept>
namespace cpv {
namespace {
bool shape(unsigned w,unsigned h){
    auto dim=[](unsigned n){return n==4||n==8||n==16||n==32;};
    return dim(w)&&dim(h)&&std::max(w,h)<=4*std::min(w,h);
}
bool valid_depth(unsigned d){return d==8||d==10||d==12;}
}
void av1_cfl_ac(unsigned d,unsigned sx,unsigned sy,unsigned w,unsigned h,
    unsigned vw,unsigned vh,std::span<const std::uint16_t> y,std::size_t stride,
    std::span<std::int16_t> ac){
    if(!valid_depth(d)||!shape(w,h)||sx>1||sy>sx||!vw||!vh||
       vw>w||vh>h||(vw|vh)%4||ac.size()!=w*h)
        throw std::runtime_error("AV1 CfL AC geometry");
    const unsigned lw=vw<<sx,lh=vh<<sy,mx=(1u<<d)-1;
    if(stride<lw||y.size()<lw||(lh-1)>(y.size()-lw)/stride)
        throw std::runtime_error("AV1 CfL luma extent");
    for(unsigned r=0;r<lh;++r)for(unsigned c=0;c<lw;++c)
        if(y[r*stride+c]>mx)throw std::runtime_error("AV1 CfL luma sample");
    unsigned total=0;
    for(unsigned r=0;r<h;++r)for(unsigned c=0;c<w;++c){
        const unsigned yr=std::min(r,vh-1)<<sy,xc=std::min(c,vw-1)<<sx;
        unsigned sum=0;
        for(unsigned j=0;j<(1u<<sy);++j)for(unsigned i=0;i<(1u<<sx);++i)
            sum+=y[(yr+j)*stride+xc+i];
        const unsigned q3=sum<<(3-sx-sy);
        ac[r*w+c]=static_cast<std::int16_t>(q3);total+=q3;
    }
    const int mean=static_cast<int>((total+w*h/2)/(w*h));
    for(auto& v:ac)v=static_cast<std::int16_t>(static_cast<int>(v)-mean);
}
void av1_predict_cfl(unsigned d,unsigned w,unsigned h,int alpha,
    std::span<const std::int16_t> ac,std::span<const std::uint16_t> top,
    std::span<const std::uint16_t> left,std::span<std::uint16_t> dst){
    if(!valid_depth(d)||!shape(w,h)||alpha< -16||alpha>16||ac.size()!=w*h||
       dst.size()!=w*h||(!top.empty()&&top.size()!=w)||(!left.empty()&&left.size()!=h))
        throw std::runtime_error("AV1 CfL prediction geometry");
    const int mx=(1<<d)-1;
    unsigned sum=0;
    for(auto edge:{top,left})for(auto v:edge){
        if(v>mx)throw std::runtime_error("AV1 CfL chroma sample");sum+=v;
    }
    for(auto v:ac)if(v< -8*mx||v>8*mx)throw std::runtime_error("AV1 CfL AC sample");
    const unsigned count=static_cast<unsigned>(top.size()+left.size());
    const int dc=count?static_cast<int>((sum+count/2)/count):(1<<(d-1));
    for(unsigned i=0;i<w*h;++i){
        const int p=alpha*static_cast<int>(ac[i]);
        const int delta=p<0?-((-p+32)/64):(p+32)/64;
        dst[i]=static_cast<std::uint16_t>(std::clamp(dc+delta,0,mx));
    }
}
}
