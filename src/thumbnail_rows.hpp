#pragma once
#include "thumbnail_core.hpp"
#include "row_sums.hpp"
#include "heif_parallel.hpp"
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
    // Area <= 2^26, divisor < 2^34. The rounded numerator is below
    // 2^42, so the upward reciprocal can overshoot by at most one
    // integer. Correct against the original divisor before narrowing.
    struct Divider {
        Wide divisor,half,multiplier;
        explicit Divider(Wide n):divisor(n),half(n/2),multiplier(((Wide(1)<<48)+n-1)/n){}
        std::uint8_t operator()(Wide sum) const{
            const auto numerator=sum+half;
            const auto q=(numerator*multiplier)>>48;
            return std::uint8_t(q-(q*divisor>numerator));
        }
    };
    Divider opaque,weighted;
public:
    ThumbnailRows(unsigned w,unsigned h,unsigned edge,const ThumbnailLimits& limits,
                  ThumbnailCancellation c,bool bottomUp=false,bool plane=false)
        :width(w),height(h),cancel(c),flip(bottomUp),
         opaque(std::max(Wide(1),Wide(w)*h)),weighted(std::max(Wide(1),Wide(w)*h*255)){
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
        integrate<Step,Alpha>(bytes,y,dy,sums,out.has_alpha);
        ++y;
    }
    // A band owns complete destination rows. At a fractional boundary
    // both neighbours read the same source row with complementary weights.
    // Only the last band carries an unfinished sum into the next batch.
    template<unsigned Step,bool Alpha>
    void batch(std::span<const std::uint8_t> bytes,std::size_t stride,unsigned count){
        const auto used=std::size_t(width)*Step;
        if(!count||count>height-y||stride<used||bytes.size()<used||
           count-1>(bytes.size()-used)/stride)
            throw ThumbnailError(ThumbnailFailure::invalid,"Invalid thumbnail batch");
        const unsigned next=(y+count)*out.height/height;
        const unsigned bands=std::min({4u,next-dy,unsigned(Wide(count)*width/131072)});
        if(bands<2||cancel.requested||decode_policy.serial){
            for(unsigned j=0;j<count;++j)append<Step,Alpha>(bytes.subspan(j*stride,used));
            return;
        }
        std::array<bool,4> flags{};
        std::vector<Cell> pending;
        heif_parallel_for(0,bands,bands,[&](std::size_t slot){
            const auto i=unsigned(slot);
            auto target=dy+(next-dy)*i/bands;
            const auto end=dy+(next-dy)*(i+1)/bands;
            const auto first=i?target*height/out.height:y;
            const auto last=i+1==bands?y+count:(end*height+out.height-1)/out.height;
            std::vector<Cell> cells;
            if(i)cells.resize(out.width);
            else cells.swap(sums);
            for(auto j=first;j<last;++j)
                integrate<Step,Alpha>(bytes.subspan((j-y)*stride,used),j,target,cells,flags[i]);
            if(i+1==bands)pending.swap(cells);
        });
        sums.swap(pending);
        for(bool flag:flags)out.has_alpha|=flag;
        y+=count;
        dy=next;
    }
private:
    template<unsigned Step,bool Alpha>
    void integrate(std::span<const std::uint8_t> bytes,unsigned source,unsigned& target,
                   std::vector<Cell>& cells,bool& transparent){
        const auto bottom=(source+1)*out.height,boundary=(target+1)*height;
        const unsigned tail=bottom>boundary?bottom-boundary:0,weight=std::min(bottom,boundary)-
            std::max(source*out.height,target*height);
        const auto& divide=Alpha?weighted:opaque;
        auto dst=out.pixels.data()+4*std::size_t(flip?out.height-1-target:target)*out.width;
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
#ifdef CPV_ARM64
            // Small BGRA footprints dominate reduced JPEG and common
            // Quick Look sizes. Accumulate all four channels in parallel,
            // including the partial edges. Never load beyond a row.
            if constexpr(Step==4){
                if(col.last-col.first<9&&!decode_policy.scalar){
                    auto v=pixel_ops::weighted_span<Alpha>(bytes.data(),col.first,col.last,
                                                            col.left,col.right,out.width);
                    auto& acc=cells[i];
                    auto lo=vmlal_n_u32(vld1q_u64(acc.data()),vget_low_u32(v),weight);
                    auto hi=vmlal_n_u32(vld1q_u64(acc.data()+2),vget_high_u32(v),weight);
                    if(bottom>=boundary){
                        auto p=dst+4*i;
                        p[0]=divide(vgetq_lane_u64(lo,0));p[1]=divide(vgetq_lane_u64(lo,1));
                        p[2]=divide(vgetq_lane_u64(hi,0));
                        p[3]=Alpha?opaque(vgetq_lane_u64(hi,1)):255;
                        transparent|=p[3]!=255;
                        lo=vmull_n_u32(vget_low_u32(v),tail);
                        hi=vmull_n_u32(vget_high_u32(v),tail);
                    }
                    vst1q_u64(acc.data(),lo);vst1q_u64(acc.data()+2,hi);
                    continue;
                }
            }
#endif
            unsigned x=col.first+1;
            x=pixel_ops::accumulate_row<Step,Alpha>(bytes.data(),x,col.last,line);
            for(;x<col.last;++x)add(x,1);
            for(unsigned k=0;k<channels;++k)line[k]*=out.width;
            add(col.first,col.left);
            if(col.first!=col.last)add(col.last,col.right);
            auto& acc=cells[i];
            for(unsigned k=0;k<channels;++k)acc[k]+=Wide(line[k])*weight;
            if(bottom>=boundary){
                for(unsigned k=0;k<3;++k)dst[4*i+k]=divide(acc[k]);
                dst[4*i+3]=Alpha?opaque(acc[3]):255;
                transparent|=dst[4*i+3]!=255;
                for(unsigned k=0;k<channels;++k)acc[k]=Wide(line[k])*tail;
            }
        }
        if(bottom>=boundary)++target;
    }
public:
    ThumbnailBitmap finish(){
        cancel.check();
        if(y!=height||dy!=out.height)throw ThumbnailError(ThumbnailFailure::invalid,"Incomplete thumbnail");
        return std::move(out);
    }
};
}
