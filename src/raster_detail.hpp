#pragma once
#include "flat_raster.hpp"
#include "viewport.hpp"
#include "photo_detail.hpp"
#include <cmath>

namespace cpv {
// Both front ends ask for backing pixels in unrotated page coordinates.
// Include the interpolation footprint and map it back at the original origin.
inline Image raster_detail(TiffInput in,const TiffPage* page,const FlatRaster* flat,SvgViewport r,
                           const PhotoDetail* photoSource=nullptr){
    if(r.stop.stop_requested()||!r.pageWidth||!r.pageHeight||!r.width||!r.height||
       r.width>r.pageWidth||r.height>r.pageHeight||r.x>r.pageWidth-r.width||r.y>r.pageHeight-r.height||
       (!page&&!flat&&!photoSource))throw std::runtime_error("Invalid raster viewport");
    auto level=photoSource?TiffLevel{0,photoSource->width,photoSource->height,1,false}:flat?TiffLevel{0,flat->width,flat->height,1,false}:tiff_level(*page,std::max(r.pageWidth,r.pageHeight));
    const auto sw=level.orientation>=5?level.height:level.width;
    const auto sh=level.orientation>=5?level.width:level.height;
    auto read=[&](TiffRegion region){
        if(photoSource)return photoSource->region(region.x,region.y,region.width,region.height,r.stop);
        return flat?flat_region(in,*flat,region,r.stop):decode_tiff_region(in,level.offset,region);
    };
    if(sw==r.pageWidth&&sh==r.pageHeight)return read({r.x,r.y,r.width,r.height});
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
    auto src=read(area);
    return viewport::raster_region(src,r,r.stop,x/sx,y/sy,w/sx,h/sy);
}
}
