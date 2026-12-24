#pragma once
#include "thumbnail_core.hpp"
#include "row_sums.hpp"
#include <algorithm>
#include <array>
#include <numeric>

namespace cpv {
// Only a validated grayscale plane streamed without a BGRA source
// raster may use the larger coded-image budget.
ThumbnailSize thumbnail_row_size(std::uint32_t w,std::uint32_t h,std::uint32_t edge,
                                 const ThumbnailLimits& limits,bool plane);
// Integrate one scanline at a time. Horizontal sums have a common denominator
// of width, vertical sums of height. Do not round or premultiply to bytes
// between passes. At most two destination rows intersect a source row.
class ThumbnailRows {
    using Wide=std::uint64_t;
    using Cell=std::array<Wide,4>;
    struct Column {unsigned first,last,left,right;};
    unsigned width,height,y=0,dy=0;
    ThumbnailBitmap out;
    std::vector<Column> columns;
    std::vector<Cell> sums;
    ThumbnailCancellation cancel;
    bool flip;
public:
    ThumbnailRows(unsigned w,unsigned h,unsigned edge,const ThumbnailLimits& limits,
                  ThumbnailCancellation c,bool bottomUp=false,bool plane=false)
        :width(w),height(h),cancel(c),flip(bottomUp){
        auto size=thumbnail_row_size(w,h,edge,limits,plane);
        auto nx=w+size.width-std::gcd(w,size.width);
        auto ny=h+size.height-std::gcd(h,size.height);
        if(limits.resize_taps>64ull*1024*1024||Wide(nx)*ny>limits.resize_taps)
            throw ThumbnailError(ThumbnailFailure::budget,"Thumbnail resize work limit");
        out.width=size.width;out.height=size.height;
        out.pixels.resize(std::size_t(size.width)*size.height*4);
        sums.resize(size.width);
        columns.reserve(size.width);
        for(unsigned x=0;x<size.width;++x){
            auto l=x*w,r=l+w,a=l/size.width,b=(r-1)/size.width;
            columns.push_back({a,b,(a+1)*size.width-l,r-b*size.width});
        }
    }
    template<unsigned Step,bool Alpha>
    void append(std::span<const std::uint8_t> bytes){
        static_assert((Step==3&&!Alpha)||Step==4);
        cancel.check();
        if(y>=height||bytes.size()<std::size_t(width)*Step)
            throw ThumbnailError(ThumbnailFailure::invalid,"Invalid thumbnail row");
        const auto bottom=(y+1)*out.height,boundary=(dy+1)*height;
        const unsigned tail=bottom>boundary?bottom-boundary:0,weight=out.height-tail;
        const Wide den=Wide(width)*height,divisor=Alpha?den*255:den;
        auto dst=out.pixels.data()+4*std::size_t(flip?out.height-1-dy:dy)*out.width;
        for(unsigned i=0;i<out.width;++i){
            const auto col=columns[i];
            // 65025 * 65536 fits unsigned. Only the two fractional end
            // pixels need horizontal weights, even on very wide strips.
            unsigned line[4]{};
            auto add=[&](unsigned x,unsigned wx){
                auto p=bytes.data()+Step*x;
                if constexpr(Alpha){wx*=p[3];line[3]+=wx;}
                for(unsigned k=0;k<3;++k)line[k]+=wx*p[k];
            };
            constexpr unsigned channels=Alpha?4:3;
            unsigned x=col.first+1;
            x=pixel_ops::accumulate_row<Step,Alpha>(bytes.data(),x,col.last,line);
            for(;x<col.last;++x)add(x,1);
            for(unsigned k=0;k<channels;++k)line[k]*=out.width;
            add(col.first,col.left);
            if(col.first!=col.last)add(col.last,col.right);
            auto& acc=sums[i];
            for(unsigned k=0;k<channels;++k)acc[k]+=Wide(line[k])*weight;
            if(bottom>=boundary){
                for(unsigned k=0;k<3;++k)dst[4*i+k]=std::uint8_t((acc[k]+divisor/2)/divisor);
                dst[4*i+3]=Alpha?std::uint8_t((acc[3]+den/2)/den):255;
                out.has_alpha|=dst[4*i+3]!=255;
                for(unsigned k=0;k<channels;++k)acc[k]=Wide(line[k])*tail;
            }
        }
        if(bottom>=boundary)++dy;
        ++y;
    }
    ThumbnailBitmap finish(){
        cancel.check();
        if(y!=height||dy!=out.height)throw ThumbnailError(ThumbnailFailure::invalid,"Incomplete thumbnail");
        return std::move(out);
    }
};
}
