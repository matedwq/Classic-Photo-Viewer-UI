#pragma once
#include "media.hpp"
#include "viewport.hpp"
#include "zoom_model.hpp"

namespace cpv::mac {
// Keep page coordinates in backing pixels even for a rotated view on Retina.
// Split only the visible rectangle. Small requests don't pay for offscreen tiles.
inline std::vector<viewport::Tile> regions(zoom_model::Rect r,int w,int h,unsigned turns){
    int x=std::max(0,r.left),y=std::max(0,r.top);
    int endX=std::min(w,r.right),endY=std::min(h,r.bottom);
    if(endX<=x||endY<=y)return {};
    viewport::View v{0,0,turns%4,0,unsigned(r.right-r.left),unsigned(r.bottom-r.top)};
    std::vector<viewport::Tile> out;
    constexpr int side=2048;
    // Bound retained surfaces even for a window spanning several monitors.
    if(std::uint64_t(endX-x)*(endY-y)>48ull*1024*1024)return {};
    for(int j=y;j<endY;j+=side)
        for(int i=x;i<endX;i+=side)
            out.push_back({v,unsigned(i-r.left),unsigned(j-r.top),
                unsigned(std::min(side,endX-i)),unsigned(std::min(side,endY-j))});
    return out;
}

inline Image detail_region(Media& m,const viewport::Tile& tile,std::stop_token stop){
    if(stop.stop_requested())throw std::runtime_error("Cancelled");
    auto r=tile.region();
    if(m.vector)
        return viewport::orient(viewport::vector_region(*m.vector,r,stop),tile.view.turns);
    const auto level=tiff_level(m.directories.at(m.page),std::max(r.pageWidth,r.pageHeight));
    const auto sw=level.orientation>=5?level.height:level.width;
    const auto sh=level.orientation>=5?level.width:level.height;
    double sx=double(sw)/r.pageWidth,sy=double(sh)/r.pageHeight;
    auto first=[](unsigned x,double scale){return unsigned(std::max(0.,std::floor(x*scale)-2));};
    unsigned x=first(r.x,sx),y=first(r.y,sy);
    auto w=unsigned(std::min(double(sw),std::ceil((r.x+r.width)*sx)+2))-x;
    auto h=unsigned(std::min(double(sh),std::ceil((r.y+r.height)*sy)+2))-y;
    TiffRegion area{x,y,w,h};
    if(w>r.width+4||h>r.height+4){
        area.targetWidth=std::min(w,r.width+4);
        area.targetHeight=std::min(h,r.height+4);
    }
    TiffInput input{std::span<const std::uint8_t>(m.tiff)};
    auto src=decode_tiff_region(input,level.offset,area);
    auto result=viewport::raster_region(src,r,stop,x/sx,y/sy,w/sx,h/sy);
    return viewport::orient(std::move(result),tile.view.turns);
}
}
