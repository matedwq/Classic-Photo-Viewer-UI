#pragma once
#include "bmp.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>

namespace cpv::toolbar {
// Cubic interpolation of the already composited, opaque toolbar only.
// Q12 weights sum to one, including at the clamped edges.
struct Kernel {
    int index[4],weight[4];
};
inline std::vector<Kernel> kernels(int input,int output,int start,int count){
    std::vector<Kernel> result(count);
    for(int n=0;n<count;++n){
        const double p=(n+start+0.5)*input/output-0.5;
        const int base=static_cast<int>(std::floor(p));
        const double t=p-base,u=1-t;
        Kernel& k=result[n];
        for(int i=0;i<4;++i)k.index[i]=std::clamp(base+i-1,0,input-1);
        k.weight[0]=static_cast<int>(std::lround(-2048*t*u*u));
        k.weight[2]=static_cast<int>(std::lround(2048*t*(1+4*t-3*t*t)));
        k.weight[3]=static_cast<int>(std::lround(-2048*u*t*t));
        k.weight[1]=4096-k.weight[0]-k.weight[2]-k.weight[3];
    }
    return result;
}
inline Image enlarged_region(const Image& src,int width,int height,int left,int top,int w,int h){
    if(!src.width||!src.height||src.width>512||src.height>128||
       src.pixels.size()!=4ull*src.width*src.height||width<int(src.width)||height<int(src.height)||
       width>4096||height>1024||left<0||top<0||w<=0||h<=0||left>width-w||top>height-h)
        throw std::invalid_argument("invalid toolbar dimensions");
    const auto xs=kernels(src.width,width,left,w),ys=kernels(src.height,height,top,h);
    // Retain four fractional bits through the horizontal pass. Clip to
    // adjacent source samples so sharp highlights acquire no outer fringe.
    std::vector<std::array<int,3>> rows(std::size_t(w)*src.height);
    auto sample=[](const Kernel& k,auto get){
        int sum=0;for(int i=0;i<4;++i)sum+=get(k.index[i])*k.weight[i];
        const int a=get(k.index[1]),b=get(k.index[2]);
        return std::clamp(sum,4096*std::min(a,b),4096*std::max(a,b));
    };
    for(unsigned y=0;y<src.height;++y){
        const auto* row=src.pixels.data()+4*y*src.width;
        for(int x=0;x<w;++x)for(int c=0;c<3;++c)
            rows[y*w+x][c]=(sample(xs[x],[&](int i){return int(row[4*i+c]);})+128)>>8;
    }
    Image out{unsigned(w),unsigned(h),std::vector<std::uint8_t>(std::size_t(w)*h*4,255)};
    for(int y=0;y<h;++y)for(int x=0;x<w;++x)for(int c=0;c<3;++c)
        out.pixels[4*(y*w+x)+c]=static_cast<std::uint8_t>((sample(ys[y],[&](int i){return rows[i*w+x][c];})+32768)>>16);
    return out;
}
}
