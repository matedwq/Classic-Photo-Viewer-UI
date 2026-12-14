#include "av1_raster_prediction.hpp"
#include "av1_intra_prediction.hpp"
#include "av1_directional_prediction.hpp"
#include <algorithm>
#include <array>
#include <stdexcept>
namespace cpv {
namespace {
bool dim(unsigned n){return n==4||n==8||n==16||n==32||n==64;}
}
Av1RasterPredictionResult av1_predict_raster_intra(const Av1PredictionPlane& p,
    unsigned depth,unsigned x,unsigned y,unsigned w,unsigned h,unsigned coded,
    int delta,bool tr,bool bl,bool filter,bool smooth,std::span<std::uint16_t> dst){
    if((depth!=8&&depth!=10&&depth!=12)||!dim(w)||!dim(h)||
       std::max(w,h)>4*std::min(w,h)||coded>12||dst.size()!=w*h)
        throw std::runtime_error("AV1 raster prediction parameters");
    if(!p.width||!p.height||(p.width|p.height|p.tile_x0|p.tile_y0|p.tile_x1|p.tile_y1|x|y)%4||
       p.stride<p.width||p.height>p.pixels.size()/p.stride||
       p.tile_x0>=p.tile_x1||p.tile_y0>=p.tile_y1||
       p.tile_x1>p.width||p.tile_y1>p.height||
       x<p.tile_x0||x>=p.tile_x1||y<p.tile_y0||y>=p.tile_y1||
       p.height/4>p.ready.size()/(p.width/4)||
       (!p.saved_top.empty()&&p.saved_top.size()!=p.width))
        throw std::runtime_error("AV1 raster prediction plane");
    const bool ht=y>p.tile_y0,hl=x>p.tile_x0;
    const unsigned aw=std::min(w,p.tile_x1-x),ah=std::min(h,p.tile_y1-y);
    const unsigned nt=ht?std::min(tr?2*w:w,p.tile_x1-x):0;
    const unsigned nl=hl?std::min(bl?2*h:h,p.tile_y1-y):0;
    auto ready=[&](unsigned px,unsigned py){
        if(!p.ready[std::size_t(py/4)*(p.width/4)+px/4])
            throw std::runtime_error("AV1 raster prediction reference not reconstructed");
    };
    auto get=[&](unsigned px,unsigned py){
        ready(px,py);
        return p.pixels[std::size_t(py)*p.stride+px];
    };
    auto get_top=[&](unsigned px){
        ready(px,y-1);
        return p.saved_top.empty()?p.pixels[std::size_t(y-1)*p.stride+px]:p.saved_top[px];
    };
    std::array<std::uint16_t,128> top{},left{};
    for(unsigned i=0;i<nt;++i)top[i]=get_top(x+i);
    for(unsigned i=0;i<nl;++i)left[i]=get(x-1,y+i);
    const auto corner=ht&&hl?get_top(x-1):std::uint16_t{};
    const auto e=av1_prepare_intra_edges(depth,w,h,coded,delta,
        std::span(top).first(nt),std::span(left).first(nl),corner,tr,bl,filter);
    using M=Av1PreparedMode;
    using B=Av1BasicPred;
    const unsigned ext=std::min(w,h);
    if(e.mode==M::zone1||e.mode==M::zone2||e.mode==M::zone3){
        const auto t=std::span(e.top).first(w+ext),l=std::span(e.left).first(h+ext);
        if(filter)av1_predict_directional_filtered(depth,w,h,e.angle,t,l,e.corner,smooth,aw,ah,dst);
        else av1_predict_directional(depth,w,h,e.angle,t,l,e.corner,dst);
    }else{
        B mode;
        switch(e.mode){
            case M::dc:mode=B::dc;break;
            case M::dc_top:mode=B::dc_top;break;
            case M::dc_left:mode=B::dc_left;break;
            case M::dc_mid:mode=B::dc_mid;break;
            case M::vertical:mode=B::vertical;break;
            case M::horizontal:mode=B::horizontal;break;
            case M::paeth:mode=B::paeth;break;
            case M::smooth:mode=B::smooth;break;
            case M::smooth_vertical:mode=B::smooth_vertical;break;
            case M::smooth_horizontal:mode=B::smooth_horizontal;break;
            default:throw std::runtime_error("AV1 raster prediction mode");
        }
        av1_predict_basic(depth,w,h,mode,std::span(e.top).first(w),std::span(e.left).first(h),e.corner,dst);
    }
    return {e.mode,e.angle};
}
}
