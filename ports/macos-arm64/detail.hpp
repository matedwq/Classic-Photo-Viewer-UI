#pragma once
#include "media.hpp"
#include "raster_detail.hpp"
#include "zoom_model.hpp"

namespace cpv::mac {
// Keep page coordinates in backing pixels even for a rotated view on Retina.
// Split only the visible rectangle. Small requests don't pay for offscreen tiles.
inline std::vector<viewport::Tile> regions(zoom_model::Rect r,int w,int h,unsigned turns,bool document=false){
    int x=std::max(0,r.left),y=std::max(0,r.top);
    int endX=std::min(w,r.right),endY=std::min(h,r.bottom);
    if(endX<=x||endY<=y)return {};
    viewport::View v{0,0,turns%4,0,unsigned(r.right-r.left),unsigned(r.bottom-r.top)};
    std::vector<viewport::Tile> out;
    constexpr int side=2048;
    // Bound retained surfaces even for a window spanning several monitors.
    if(std::uint64_t(endX-x)*(endY-y)>48ull*1024*1024)return {};
    // Keep interior document tiles fixed in page space during a pan.
    // Clip the perimeter to the screen, even for an enormous virtual page.
    if(document){
        constexpr int cell=1024;
        for(int j=y;j<endY;){
            int bottom=std::min(endY,j+(cell-(j-r.top)%cell));
            for(int i=x;i<endX;){
                int right=std::min(endX,i+(cell-(i-r.left)%cell));
                out.push_back({v,unsigned(i-r.left),unsigned(j-r.top),
                    unsigned(right-i),unsigned(bottom-j)});
                i=right;
            }
            j=bottom;
        }
        return out;
    }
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
    if(m.source){m.source->stop=stop;m.source->verify();}
    r.stop=stop;
    auto result=raster_detail(m.raster_input(),(m.flat||m.photoSource)?nullptr:&m.directories.at(m.page),
        m.flat?&*m.flat:nullptr,r,m.photoSource.get());
    if(m.source)m.source->verify();
    return viewport::orient(std::move(result),tile.view.turns);
}
}
