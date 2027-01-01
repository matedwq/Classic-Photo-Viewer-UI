#pragma once
#include "thumbnail_core.hpp"
#include "row_sums.hpp"
#include "heif_parallel.hpp"
#include <algorithm>
#include <array>
#include <numeric>
#include <cstring>
#include <memory>

namespace cpv {
// The larger coded-image budget requires validated scanlines without
// a full BGRA allocation (grayscale plane or opaque HEVC strips).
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
    std::vector<std::uint8_t> strip;
    std::vector<unsigned> columnScratch;
#if defined(CPV_ARM64) && defined(__APPLE__)
    // Overlap inflate/unfilter with one independent NEON reduction. Only
    // the producer touches y, dy and strip. Drain before reusing the second
    // buffer or unwinding the PNG decoder (including CRC and cancel errors).
    struct Pending {
        DecodeLanes lane{2};
        dispatch_group_t group=lane.count()>1?dispatch_group_create():nullptr;
        std::vector<std::uint8_t> data;
        ThumbnailRows* owner{};
        unsigned first{},target{},end{};
        void join(){
            if(group)dispatch_group_wait(group,DISPATCH_TIME_FOREVER);
        }
        ~Pending(){
            join();
            if(group)dispatch_release(group);
        }
    };
    std::unique_ptr<Pending> pending;
    unsigned batchFirst=0,batchTarget=0;
    template<unsigned Step,bool Alpha>
    void enqueue(unsigned first,unsigned target,unsigned end){
        auto& job=*pending;
        job.join();
        job.data.swap(strip);
        job.owner=this;job.first=first;job.target=target;job.end=end;
        dispatch_group_async_f(job.group,dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0),
                               &job,[](void* argument){
            auto& current=*static_cast<Pending*>(argument);
            auto& r=*current.owner;
            // All storage, including the column sums, is preallocated.
            const unsigned stride=r.width*Step;
            for(auto t=current.target;t<current.end;++t){
                const unsigned a=t*r.height/r.out.height,b=((t+1)*r.height-1)/r.out.height;
                r.vertical<Step,false,Alpha>(current.data.data()+(a-current.first)*stride,
                    stride,a,b,t,r.columnScratch,&r.out.has_alpha);
            }
        });
    }
#endif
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
#if defined(CPV_ARM64) && defined(__APPLE__)
    ~ThumbnailRows(){ pending.reset(); }
#endif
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
    // One exact horizontal sum per intersection of a constant BGRA run
    // and a destination row. Include a fractional last scanline only once.
    void append_equal(std::span<const std::uint8_t> line,unsigned count){
        if(!count||count>height-y||line.size()!=std::size_t(width)*4)
            throw ThumbnailError(ThumbnailFailure::invalid,"Invalid thumbnail run");
        while(count){
            cancel.check();
            const auto stop=((dy+1)*height-1)/out.height+1;
            const auto n=std::min(stop-y,count);
            integrate<4,true>(line,y,dy,sums,out.has_alpha,n);
            y+=n;
            count-=n;
        }
    }
private:
    // A 2:1 box has four equal weights. Keep the colour products
    // unrounded until all four pixels contribute, including hidden RGB.
    void half_row(unsigned target,bool& alphaSeen,const std::uint8_t* top,const std::uint8_t* bottom){
        auto* dst=out.pixels.data()+4*std::size_t(target)*out.width;
        unsigned i=0;
#ifdef CPV_ARM64
        i=pixel_ops::half_bgra(top,bottom,dst,out.width,alphaSeen);
#endif
        for(;i<out.width;++i){
            const auto *a=top+8*i,*b=bottom+8*i;
            const unsigned alpha=a[3]+a[7]+b[3]+b[7];
            dst[4*i+3]=std::uint8_t((alpha+2)/4);
            alphaSeen|=dst[4*i+3]!=255;
            for(unsigned k=0;k<3;++k){
                const unsigned total=a[k]*a[3]+a[k+4]*a[7]+b[k]*b[3]+b[k+4]*b[7];
                dst[4*i+k]=std::uint8_t((total+510)/1020);
            }
        }
    }
    void pair_rows(const std::uint8_t* top,const std::uint8_t* bottom){
        half_row(dy,out.has_alpha,top,bottom);
        ++dy;
        y+=2;
    }
public:
    bool try_half(std::span<const std::uint8_t> bytes){
        if(y||dy||flip||decode_policy.scalar||width!=2*out.width||height!=2*out.height||
           bytes.size()!=Wide(width)*height*4)return false;
#ifdef CPV_ARM64
        if(!cancel.requested&&Wide(width)*height>=524288){
            // Each band owns complete destination rows. Publish opacity
            // only after joining the workers, without sharing row cursors.
            const unsigned bands=std::min({arm_decode_capacity(),out.height,
                                          1+unsigned(Wide(width)*height/262144)});
            std::array<bool,6> alpha{};
            heif_parallel_for(0,bands,bands,[&](size_t lane){
                bool seen=false;
                unsigned end=unsigned((lane+1)*out.height/bands);
                for(unsigned row=unsigned(lane*out.height/bands);row<end;++row){
                    auto top=bytes.data()+size_t(row)*8*width;
                    half_row(row,seen,top,top+4*width);
                }
                alpha[lane]=seen;
            });
            for(bool seen:alpha)out.has_alpha|=seen;
            y=height;dy=out.height;
            return true;
        }
#endif
        for(;y<height;){
            cancel.check();
            auto row=bytes.data()+std::size_t(y)*width*4;
            pair_rows(row,row+width*4);
        }
        return true;
    }
    // Each distinct row of a compact poster needs just one horizontal
    // reduction. Intersect its run with complete output footprints in
    // disjoint bands. No byte-sized intermediate or rounded alpha.
    template<class Packed>
    void poster(const Packed& packed){
        if(y||packed.width()!=width||packed.height()!=height||packed.ends().empty()||
           packed.ends().back()!=height)
            throw ThumbnailError(ThumbnailFailure::invalid,"Invalid poster runs");
        if(decode_policy.scalar||width<128||height<32){
            packed.each_run([&](auto row,unsigned n){append_equal(row,n);});
            return;
        }
        if(!flip&&width==2*out.width&&height==2*out.height){
            const std::uint8_t* carry=nullptr;
            packed.each_run([&](auto line,unsigned n){
                cancel.check();
                if(carry){
                    pair_rows(carry,line.data());
                    carry=nullptr;
                    --n;
                }
                if(n>=2){
                    pair_rows(line.data(),line.data());
                    const auto stride=std::size_t(out.width)*4;
                    const auto* prev=out.pixels.data()+(dy-1)*stride;
                    for(unsigned j=1;j<n/2;++j){
                        std::memcpy(out.pixels.data()+dy*stride,prev,stride);
                        ++dy;
                        y+=2;
                    }
                }
                if(n&1)carry=line.data();
            });
            return;
        }
        const auto bands=std::min({out.height,4u,1+unsigned(Wide(width)*packed.ends().size()/131072)});
        std::array<bool,4> alpha{};
        heif_parallel_for(0,bands,bands,[&](std::size_t band){
            auto first=unsigned(out.height*band/bands),last=unsigned(out.height*(band+1)/bands);
            std::vector<Cell> cells(out.width);
            unsigned end=0;
            packed.each_run([&](auto row,unsigned count){
                const auto top=end;
                end+=count*out.height;
                if(top>=last*height||end<=first*height)return;
                cancel.check();
                const auto a=std::max(first,top/height),b=std::min(last,(end-1)/height+1);
                // A complete output footprint inside one run has
                // exactly the same samples in every column. Compute the
                // first such line once. Keep the fractional edges distinct.
                const auto fullFirst=std::max(a,(top+height-1)/height);
                const auto fullEnd=std::min(b,end/height);
                const bool copy=fullFirst+1<fullEnd;
                for(unsigned i=0;i<out.width;++i){
                    auto c=columns[i];
                    unsigned line[4]{};
#ifdef CPV_ARM64
                    vst1q_u32(line,pixel_ops::weighted_span<true>(row.data(),c.first,c.last,c.left,c.right,out.width));
#else
                    auto add=[&](unsigned x,unsigned weight){
                        auto p=row.data()+4*x;
                        weight*=p[3];line[3]+=weight;
                        for(unsigned k=0;k<3;++k)line[k]+=p[k]*weight;
                    };
                    add(c.first,c.left);
                    for(unsigned x=c.first+1;x<c.last;++x)add(x,out.width);
                    if(c.first!=c.last)add(c.last,c.right);
#endif
                    auto& acc=cells[i];
                    for(auto j=a;j<b;++j){
                        const auto boundary=(j+1)*height;
                        auto weight=std::min(end,boundary)-std::max(top,j*height);
                        for(unsigned k=0;k<4;++k)acc[k]+=Wide(line[k])*weight;
                        if(end>=boundary){
                            auto dst=out.pixels.data()+4*(std::size_t(flip?out.height-1-j:j)*out.width+i);
                            for(unsigned k=0;k<3;++k)dst[k]=weighted(acc[k]);
                            dst[3]=opaque(acc[3]);
                            alpha[band]|=dst[3]!=255;
                            acc={};
                            if(copy&&j==fullFirst)j=fullEnd-1;
                        }
                    }
                }
                if(copy){
                    auto scan=[&](unsigned j){
                        return out.pixels.data()+4*std::size_t(flip?out.height-1-j:j)*out.width;
                    };
                    for(auto j=fullFirst+1;j<fullEnd;++j)
                        std::memcpy(scan(j),scan(fullFirst),4*out.width);
                }
            });
        });
        for(bool flag:alpha)out.has_alpha|=flag;
        y=height;dy=out.height;
    }
    // Native PNG rows arrive in order. Keep the fractional boundary
    // scanline between strips, with a bounded pair of buffers on Apple.
    template<unsigned Step,bool Alpha>
    void png_row(std::span<const std::uint8_t> line){
        constexpr unsigned maxStrip=2u<<20;
        const auto stride=width*Step;
        const auto capacity=(height+out.height-1)/out.height+1;
        // Each of the two interior sums receives at most ceil(n/2)
        // columns. Widen both before combining colour times alpha.
#ifdef CPV_ARM64
        constexpr unsigned ratio=2;
#else
        // The AMD64 strip reducer accepts opaque RGB/BGRX. RGBA still
        // needs the general premultiplied integrator on this architecture.
        if constexpr(Alpha){ append<Step,true>(line);return; }
        constexpr unsigned ratio=4;
#endif
        const unsigned group=Alpha?(width/out.width+1)/2:width/out.width;
        if(!decode_policy.scalar && width>=ratio*out.width && height>=ratio*out.height &&
           height<=256*out.height && Wide(capacity)*stride<=maxStrip &&
           Wide(group)*height<=(Alpha?65536u:16777216u) && height<=65536){
            cancel.check();
            if(y>=height||dy>=out.height||line.size()!=stride)
                throw ThumbnailError(ThumbnailFailure::invalid,"Invalid PNG row");
            if(strip.empty()){
                unsigned count=capacity;
#ifdef __APPLE__
                if(!decode_policy.serial&&Wide(width)*height>=2097152&&
                   capacity*stride<=maxStrip/2){
                    pending=std::make_unique<Pending>();
                    if(pending->group){
                        // Amortise a dispatch across complete destination
                        // rows. Never exceed the original 2 MiB strip cap.
                        count=std::max(capacity,std::min(height/2,(maxStrip/2)/stride));
                        pending->data.resize(count*stride);
                        columnScratch.resize(width*4);
                    }
                }
#endif
                strip.resize(count*stride);
            }
            const auto first=dy*height/out.height,last=((dy+1)*height-1)/out.height;
#ifdef __APPLE__
            if(pending&&pending->group){
                auto* dest=strip.data()+(y-batchFirst)*stride;
                std::copy_n(line.data(),stride,dest);
                if(y==last){
                    ++dy;
                    const auto next=dy*height/out.height;
                    if(dy==out.height||next-batchFirst+capacity>strip.size()/stride){
                        enqueue<Step,Alpha>(batchFirst,batchTarget,dy);
                        batchTarget=dy;
                        batchFirst=next;
                        // dest now belongs to the read-only worker buffer.
                        if(next==y)std::copy_n(dest,stride,strip.data());
                    }
                }
                ++y;
                return;
            }
#endif
            auto* dest=strip.data()+(y-first)*stride;
            std::copy_n(line.data(),stride,dest);
            if(y==last){
                vertical<Step,false,Alpha>(strip.data(),stride,first,last,dy,columnScratch,&out.has_alpha);
                ++dy;
                if(dy<out.height && dy*height/out.height==y)
                    std::copy_n(dest,stride,strip.data());
            }
            ++y;
            return;
        }
        append<Step,Alpha>(line);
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
            auto j=first;
            if constexpr(!Alpha){
                // Adjacent bands may share an input row, never an output
                // row. Keep the streaming integrator for incomplete boxes.
                if(!decode_policy.scalar && width<=16384 && Wide(width)*height<=16777216 &&
                   width>=4*out.width && height>=4*out.height && height<=256*out.height){
                    if(!i && Wide(y)*out.height>Wide(target)*height){
                        const auto start=target;
                        while(j<last && target==start){
                            integrate<Step,false>(bytes.subspan((j-y)*stride,used),j,target,cells,flags[i]);
                            ++j;
                        }
                        // If the first box straddled a row it already holds
                        // the tail for the next one. The vertical pass reads
                        // that row directly, so discard the saved tail only
                        // when replacing a complete destination row.
                    }
                    const unsigned stop=end-(i+1==bands && (y+count)*out.height%height ? 1u : 0u);
                    if(target<stop){
                        std::vector<unsigned> scratch;
                        for(;target<stop;++target){
                            auto a=target*height/out.height,b=((target+1)*height-1)/out.height;
                            vertical<Step>(bytes.data()+(a-y)*stride,stride,a,b,target,scratch);
                        }
                        std::fill(cells.begin(),cells.end(),Cell{});
                        j=target==end?last:target*height/out.height;
                    }
                }
            }
            for(;j<last;++j)
                integrate<Step,Alpha>(bytes.subspan((j-y)*stride,used),j,target,cells,flags[i]);
            if(i+1==bands)pending.swap(cells);
        });
        sums.swap(pending);
        for(bool flag:flags)out.has_alpha|=flag;
        y+=count;
        dy=next;
    }
private:
    // A complete destination row can be reduced vertically first. The SIMD
    // pass uses regular loads, even for fractional box boundaries. Retain
    // the exact integer numerator until both directions have been integrated.
    template<unsigned Step,bool CheckAlpha=false,bool Alpha=false>
    bool vertical(const std::uint8_t* rows,std::size_t stride,unsigned first,unsigned last,
                  unsigned target,std::vector<unsigned>& scratch,[[maybe_unused]] bool* transparent=nullptr){
        const unsigned top=(first+1)*out.height-target*height;
        const unsigned bottom=(target+1)*height-last*out.height;
        scratch.resize(width*4);
#ifdef CPV_ARM64
        if constexpr(Alpha){
            static_assert(Step==4&&!CheckAlpha);
            // Many RGBA exports have long opaque strips. The samples only
            // select a strategy. The fast path verifies *every* alpha byte
            // before writing any pixels and uses the same area weights.
            if(Wide(width/out.width)*height<=16777216u&&rows[3]==255&&
               rows[4*(width/2)+3]==255&&rows[(last-first)*stride+4*width-1]==255&&
               vertical<4,true,false>(rows,stride,first,last,target,scratch))
                return true;
            pixel_ops::vertical_alpha(rows,stride,width,last-first,top,bottom,out.height,scratch.data());
        }else if constexpr(CheckAlpha){
            static_assert(Step==4);
            if(!pixel_ops::vertical_bgra<true>(rows,stride,width,last-first,top,bottom,out.height,scratch.data()))
                return false;
        }else
#endif
        pixel_ops::vertical_sums<Step>(rows,stride,width,last-first,top,bottom,out.height,scratch.data());
        auto dst=out.pixels.data()+4*std::size_t(flip?out.height-1-target:target)*out.width;
        for(const auto& c:columns){
#ifdef CPV_ARM64
            const auto* p=scratch.data()+4*c.first;
            auto a=vld1q_u32(p),b=vld1q_u32(scratch.data()+4*c.last);
            auto interior=vdupq_n_u32(0);
            auto other=vdupq_n_u32(0);
            unsigned x=c.first+1;
            for(;x+1<c.last;x+=2){
                interior=vaddq_u32(interior,vld1q_u32(scratch.data()+4*x));
                other=vaddq_u32(other,vld1q_u32(scratch.data()+4*x+4));
            }
            if(x<c.last)interior=vaddq_u32(interior,vld1q_u32(scratch.data()+4*x));
            auto finish=[&](uint32x2_t l,uint32x2_t r,uint32x2_t mid,uint32x2_t second){
                auto pair=vmlal_n_u32(vmull_n_u32(l,c.left),r,c.right);
                if constexpr(Alpha)
                    return vmlal_n_u32(vmlal_n_u32(pair,mid,out.width),second,out.width);
                return vmlal_n_u32(pair,vadd_u32(mid,second),out.width);
            };
            auto lo=finish(vget_low_u32(a),vget_low_u32(b),vget_low_u32(interior),vget_low_u32(other));
            auto hi=finish(vget_high_u32(a),vget_high_u32(b),vget_high_u32(interior),vget_high_u32(other));
            const auto& divide=Alpha?weighted:opaque;
            dst[0]=divide(vgetq_lane_u64(lo,0));dst[1]=divide(vgetq_lane_u64(lo,1));
            dst[2]=divide(vgetq_lane_u64(hi,0));
            dst[3]=Alpha?opaque(vgetq_lane_u64(hi,1)):255;
            if constexpr(Alpha)*transparent|=dst[3]!=255;
#else
            // The batch limit bounds each final numerator to 255 * 2^24.
            const auto* p=scratch.data()+Step*c.first;
            const auto* q=scratch.data()+Step*c.last;
            unsigned b=0,g=0,r=0;
            for(auto t=p+Step;t<q;t+=Step){b+=t[0];g+=t[1];r+=t[2];}
            dst[0]=opaque(p[0]*c.left+q[0]*c.right+b*out.width);
            dst[1]=opaque(p[1]*c.left+q[1]*c.right+g*out.width);
            dst[2]=opaque(p[2]*c.left+q[2]*c.right+r*out.width);
            dst[3]=255;
#endif
            dst+=4;
        }
        return true;
    }
    template<unsigned Step,bool Alpha>
    void integrate(std::span<const std::uint8_t> bytes,unsigned source,unsigned& target,
                   std::vector<Cell>& cells,bool& transparent,unsigned run=1){
        const auto bottom=(source+run)*out.height,boundary=(target+1)*height;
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
                if((Alpha||col.last-col.first<9)&&!decode_policy.scalar){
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
#ifdef CPV_ARM64
    // A band switches to weighted filtering at its first non-opaque row.
    // If the column sum would exceed 32 bits, the caller redoes the whole
    // raster with the general integrator. No partial sums are committed.
    bool try_bgra(std::span<const std::uint8_t> bytes){
        if(y||dy||cancel.requested||decode_policy.scalar||width>16384||
           width<=out.width||height<=out.height||height>256*out.height||
           bytes.size()!=Wide(width)*height*4||Wide(width)*height>16777216)
            return false;
        const auto bands=std::min({arm_decode_capacity(),out.height,1+unsigned(Wide(width)*height/262144)});

        // The sum of whole interior columns is at most
        // floor(width / out.width) * height * 65025.
        const bool fits=Wide(width/out.width)*height<=65536;
        std::array<bool,6> done{},transparent{};
        heif_parallel_for(0,bands,bands,[&](std::size_t i){
            std::vector<unsigned> scratch;
            const auto stop=unsigned((i+1)*out.height/bands);
            const auto begin=unsigned(i*out.height/bands);
#ifdef __APPLE__
            unsigned sameThrough=0;
#endif
            for(unsigned target=begin;target<stop;++target){
                const auto a=target*height/out.height,b=((target+1)*height-1)/out.height;
                const auto* start=bytes.data()+std::size_t(a)*width*4;
#ifdef __APPLE__
                // If both vertical footprints contain identical BGRA
                // rows their exact weighted averages must coincide. Only
                // reuse a completed result from this worker's own band.
                if(target!=begin){
                    const auto previous=(target-1)*height/out.height;
                    const auto checked=std::max(previous,sameThrough);
                    const auto stride=std::size_t(width)*4;
                    const auto* base=bytes.data()+checked*stride;
                    if(!std::memcmp(base,base+stride,(b-checked)*stride)){
                        sameThrough=b;
                        const auto line=std::size_t(out.width)*4;
                        auto* dest=out.pixels.data()+line*(flip?out.height-1-target:target);
                        std::memcpy(dest,flip?dest+line:dest-line,line);
                        continue;
                    }
                    sameThrough=0;
                }
#endif
                if(!fits){
                    if(!vertical<4,true>(start,width*4,a,b,target,scratch))return;
                }else{
                    // The alpha-aware path already checks promising rows
                    // for opacity. Avoid scanning a translucent row twice.
                    vertical<4,false,true>(start,width*4,a,b,target,scratch,&transparent[i]);
                }
            }
            done[i]=true;
        });
        if(std::find(done.begin(),done.begin()+bands,false)!=done.begin()+bands)return false;
        for(auto flag:transparent)out.has_alpha|=flag;
        y=height;dy=out.height;
        return true;
    }
#endif
    // A colour change inside a destination column affects that column by
    // the remaining fraction, and every column after it by the full amount.
    // Record two differences per change and prefix-sum just the reduced row.
    // Constant vertical runs share the same horizontal change list.
    bool try_indexed(std::span<const std::uint8_t> pixels,
                     std::span<const std::array<std::uint8_t,4>> palette){
        if(y||dy||flip||decode_policy.scalar||width<128||height<16||
           width<2*out.width||height<2*out.height||Wide(width)*height>(8u<<20)||
           pixels.size()!=Wide(width)*height||palette.empty()||palette.size()>256)
            return false;
        // Exactly half size has four equal weights. Binary GIF alpha
        // allows a single premultiplied sum with no intermediate rounding.
        // Four 16-bit lanes hold at most 4 * 255 + 2 apiece.
        if(width==2*out.width&&height==2*out.height){
            cancel.check();
            std::array<Wide,256> lut;
            for(std::size_t i=0;i<palette.size();++i){
                const auto& p=palette[i];
                if(p[3]&&p[3]!=255)return false;
                lut[i]=p[3]?Wide(p[0])|(Wide(p[1])<<16)|(Wide(p[2])<<32)|(Wide(255)<<48):0;
            }
            if(palette.size()<256&&*std::max_element(pixels.begin(),pixels.end())>=palette.size())
                return false;
            unsigned alpha=255;
            for(unsigned row=0;row<out.height;++row){
                cancel.check();
                const auto* a=pixels.data()+2*std::size_t(row)*width;
                const auto* b=a+width;
                auto* line=out.pixels.data()+4*std::size_t(row)*out.width;
                for(unsigned x=0;x<out.width;++x){
                    auto sum=lut[a[2*x]]+lut[a[2*x+1]]+lut[b[2*x]]+lut[b[2*x+1]];
                    auto avg=((sum+0x0002000200020002ULL)>>2)&0x00ff00ff00ff00ffULL;
                    alpha&=unsigned(avg>>48);
                    auto pairs=(avg|(avg>>8))&0x0000ffff0000ffffULL;
                    auto pixel=std::uint32_t(pairs|(pairs>>16));
                    std::memcpy(line+4*x,&pixel,4);
                }
            }
            out.has_alpha=alpha!=255;
            y=height;
            dy=out.height;
            return true;
        }
        if(std::any_of(palette.begin(),palette.end(),[](auto p){return p[3]!=255;}))
            return false;
        using RGB=std::array<std::uint32_t,3>;
        struct Step {unsigned x; RGB left,right;};
        std::vector<Step> changes;
        changes.reserve(std::min(128u,width));
        std::vector<RGB> delta(out.width+1);
        // Unsigned differences telescope modulo 2^32. Each reconstructed
        // channel is nonnegative and at most 255 * 2^23, so it is exact.
        unsigned target=0;
        for(unsigned row=0;row<height;){
            cancel.check();
            const auto* src=pixels.data()+std::size_t(row)*width;
            changes.clear();
            RGB previous{};
            for(unsigned x=0;x<width;){
                const auto index=src[x];
                // Dense rasters use the normal parallel colour reducer.
                if(index>=palette.size()||changes.size()>=width/8)return false;
                auto pos=x*out.width;
                Step step{};
                step.x=pos/width;
                auto fraction=pos%width;
                for(unsigned k=0;k<3;++k){
                    auto diff=palette[index][k]-previous[k];
                    previous[k]=palette[index][k];
                    step.left[k]=diff*(width-fraction);
                    step.right[k]=diff*fraction;
                }
                changes.push_back(step);
                auto flat=std::uint64_t(index)*0x0101010101010101ull;
                ++x;
                for(;x+8<=width;x+=8){
                    std::uint64_t word;
                    std::memcpy(&word,src+x,sizeof word);
                    if(word!=flat)break;
                }
                while(x<width&&src[x]==index)++x;
            }
            unsigned stop=row+1;
            while(stop<height&&!std::memcmp(src,pixels.data()+std::size_t(stop)*width,width))++stop;
            const unsigned bottom=stop*out.height;
            for(unsigned top=row*out.height;top<bottom;){
                const auto end=std::min(bottom,(target+1)*height);
                const auto weight=end-top;
                for(const auto& change:changes){
                    auto* d=delta.data()+change.x;
                    for(unsigned k=0;k<3;++k){
                        d[0][k]+=weight*change.left[k];
                        d[1][k]+=weight*change.right[k];
                    }
                }
                top=end;
                if(end!=(target+1)*height)break;
                RGB sum{};
                std::uint32_t pixel=0xff000000u;
                auto* line=out.pixels.data()+4*std::size_t(target)*out.width;
                for(unsigned x=0;x<out.width;++x){
                    auto& d=delta[x];
                    if(d[0]|d[1]|d[2]){
                        for(unsigned k=0;k<3;++k)sum[k]+=d[k];
                        pixel=0xff000000u|opaque(sum[0])|(unsigned(opaque(sum[1]))<<8)|
                              (unsigned(opaque(sum[2]))<<16);
                        d={};
                    }
                    std::memcpy(line+4*x,&pixel,4);
                }
                ++target;
                if(weight==height){
                    while(bottom-top>=height){
                        std::memcpy(out.pixels.data()+4*std::size_t(target)*out.width,line,4*out.width);
                        ++target;
                        top+=height;
                    }
                }
            }
            row=stop;
        }
        y=height;
        dy=target;
        return true;
    }
    ThumbnailBitmap finish(){
#if defined(CPV_ARM64) && defined(__APPLE__)
        if(pending)pending->join();
#endif
        cancel.check();
        if(y!=height||dy!=out.height)throw ThumbnailError(ThumbnailFailure::invalid,"Incomplete thumbnail");
        return std::move(out);
    }
};
}
