#pragma once
#include "bmp.hpp"
#include "decode_policy.hpp"
#include <algorithm>
#include <array>
#include <cstring>
#include <stdexcept>
#include <utility>

namespace cpv {
// Lossless vertical runs for independently displayed animation frames.
// Only the viewer opts in. Raw rectangle decoders keep their original API.
// The first replacement stays resident, and one expansion buffer serves
// every compact frame. Never pack a delta canvas or a disposal snapshot.
class AnimationRows {
    std::vector<std::uint32_t> ends_;
    std::vector<std::uint8_t> data_;
    std::uint32_t width_{},height_{};
#if defined(__APPLE__) && defined(CPV_ARM64)
    // Once repetition is demonstrated the existing expansion threshold
    // gives an upper bound on the number of distinct rows. Avoid growing
    // and copying a multi-megabyte buffer several times per frame. Wait
    // for the first 32 lines to avoid speculative reserves on photos.
    void reserve_repeated(std::size_t stride,unsigned height,unsigned decoded){
        if(decoded>=32 && ends_.size()*2<=decoded && data_.capacity()<(height/3+1)*stride){
            auto rows=height/3+1;
            if(rows*stride<=(4u<<20)){
                data_.reserve(rows*stride);
                ends_.reserve(rows);
            }
        }
    }
#endif
    // Probe both edges in large blocks before narrowing to cache lines.
    // The remaining interior is always copied, including hidden RGB.
    static auto changed(const std::uint8_t* a,const std::uint8_t* b,std::size_t stride){
        std::size_t l=0,r=stride;
        for(std::size_t step:{1024u,128u,32u}){
            while(r-l>=step&&!std::memcmp(a+l,b+l,step))l+=step;
            while(r-l>=step&&!std::memcmp(a+r-step,b+r-step,step))r-=step;
        }
        return std::pair{l,r};
    }
public:
    bool matches(const Image& im)const noexcept{
        return width_ && width_==im.width && height_==im.height && im.pixels.empty();
    }
    // The PNG reader can emit rows directly, without first allocating
    // a full intermediate frame. Fall back once the sample is diverse.
    template<class Decode> Image collect(unsigned w,unsigned h,Decode decode,const bool* sameRow=nullptr){
        if(!w||!h||std::uint64_t(w)*h>(8u<<20)||!ends_.empty())
            throw std::runtime_error("Animation dimensions");
        const auto stride=std::size_t(w)*4;
        Image out{w,h,{}};
        unsigned y=0;
        bool flat=false;
        decode([&](std::span<const std::uint8_t> row){
            if(row.size()!=stride||y>=h)throw std::runtime_error("Animation row");
            ++y;
            if(flat){out.pixels.insert(out.pixels.end(),row.begin(),row.end());return;}
            if(y>1&&((sameRow&&*sameRow)||!std::memcmp(data_.data()+data_.size()-stride,row.data(),stride)))
                ends_.back()=y;
            else{
#if defined(__APPLE__) && defined(CPV_ARM64)
                if(data_.capacity()-data_.size()<stride)reserve_repeated(stride,h,y-1);
#endif
                ends_.push_back(y);
                data_.insert(data_.end(),row.begin(),row.end());
            }
            // Stop growing a second buffer before a photographic frame
            // reaches the full raster size. Restore the prefix just once.
            if((y==32&&ends_.size()>20)||ends_.size()>h/3){
                width_=w;height_=y;
                out.pixels.reserve(stride*h);
                expand(out);out.height=h;
                *this={};flat=true;
            }
        });
        if(y!=h)throw std::runtime_error("Short animation frame");
        if(!flat){width_=w;height_=h;}
        return out;
    }
    // For an independently decoded run of equal VP8L rows. Abandon
    // compaction early for photographs and restore the prefix once.
    bool append_run(std::span<const std::uint8_t> row,unsigned count,Image& im){
        const auto stride=std::size_t(im.width)*4;
        if(!count||!im.width||height_>im.height||count>im.height-height_||
           row.size()!=stride||(height_&&width_!=im.width)||!im.pixels.empty())
            throw std::runtime_error("Invalid animation run");
        width_=im.width;height_+=count;
        if(!ends_.empty()&&!std::memcmp(data_.data()+data_.size()-stride,row.data(),stride))
            ends_.back()=height_;
        else{
#if defined(__APPLE__) && defined(CPV_ARM64)
            if(data_.capacity()-data_.size()<stride)reserve_repeated(stride,im.height,height_-count);
#endif
            ends_.push_back(height_);
            data_.insert(data_.end(),row.begin(),row.end());
        }
        if((height_>=32&&ends_.size()*8>5*height_)||ends_.size()>im.height/3){
            const auto h=im.height;
            im.pixels.reserve(stride*h);
            expand(im);im.height=h;
            *this={};
            return false;
        }
        return true;
    }
    bool pack(Image& im){
        const auto stride=std::size_t(im.width)*4;
        if(!ends_.empty()||stride<256||im.height<32||im.height>65536||
           im.pixels.size()<(512u<<10)||im.pixels.size()>(32u<<20)||
           im.pixels.size()!=stride*im.height)return false;
        const auto* src=im.pixels.data();
        auto equal=[&](unsigned y){
            const auto* row=src+stride*y;
            return std::memcmp(row,row-stride,stride)==0;
        };
        // Photographs generally fail the cheap sample. Every actual
        // equality decision below compares the entire unmodified row.
        unsigned same=0;
        for(unsigned i=0;i<12;++i)same+=equal(1+((i*2654435761u)%(im.height-1)));
        if(same<6)return false;
        std::vector<std::uint32_t> ends;
        for(unsigned y=1;y<im.height;++y){
            if(!equal(y))ends.push_back(y);
            if(ends.size()>=im.height/2)return false;
        }
        ends.push_back(im.height);
        std::vector<std::uint8_t> rows;
        rows.reserve(stride*ends.size());
        unsigned first=0;
        for(auto last:ends){
            const auto* p=src+stride*first;
            rows.insert(rows.end(),p,p+stride);
            first=last;
        }
        width_=im.width;height_=im.height;
        ends_.swap(ends);data_.swap(rows);
        std::vector<std::uint8_t>().swap(im.pixels);
        return true;
    }
    void expand(Image& dst,const AnimationRows* previous=nullptr)const{
        if(!width_||ends_.empty()||ends_.back()!=height_)throw std::runtime_error("Missing animation rows");
        const auto stride=std::size_t(width_)*4;
        // Compare the intersections of two sets of runs. A single byte
        // comparison of their representatives is sufficient for the whole
        // band, even when the frames have different run boundaries.
        const bool patch=previous&&!decode_policy.scalar&&previous->width_==width_&&
            previous->height_==height_&&dst.width==width_&&dst.height==height_&&
            dst.pixels.size()==stride*height_&&!previous->ends_.empty()&&
            previous->ends_.back()==height_;
        dst.width=width_;dst.height=height_;
        const bool append=dst.pixels.empty();
        if(append)dst.pixels.reserve(stride*height_);
        else dst.pixels.resize(stride*height_);
        unsigned y=0,prior=0;
        auto* row=data_.data();
        for(auto end:ends_){
            while(y<end){
                unsigned stop=end;
                if(patch){
                    while(previous->ends_[prior]<=y)++prior;
                    stop=std::min(stop,previous->ends_[prior]);
                    const auto* old=previous->data_.data()+stride*prior;
                    if(!std::memcmp(row,old,stride)){
                        y=stop;
                        continue;
                    }
                    // Reuse the unmodified edges of an entire band. Every
                    // destination row in this intersection contains old.
                    // Compare whole pixels, including RGB under zero alpha.
                    if(stop-y>=2&&stride>=512){
                        auto [left,right]=changed(row,old,stride);
                        if(left||right<stride){
                            for(;y<stop;++y)std::memcpy(dst.pixels.data()+stride*y+left,row+left,right-left);
                            continue;
                        }
                    }
                }
                for(;y<stop;++y){
                    if(append)dst.pixels.insert(dst.pixels.end(),row,row+stride);
                    else std::memcpy(dst.pixels.data()+stride*y,row,stride);
                }
            }
            row+=stride;
        }
    }
    unsigned width()const noexcept{return width_;}
    unsigned height()const noexcept{return height_;}
    std::span<const std::uint32_t> ends()const noexcept{return ends_;}
    template<class Sink> void each_run(Sink sink)const{
        const auto stride=std::size_t(width_)*4;
        unsigned start=0;
        for(std::size_t i=0;i<ends_.size();++i){
            sink(std::span(data_).subspan(i*stride,stride),ends_[i]-start);
            start=ends_[i];
        }
    }
    // The retired provider is already premultiplied. Compare the converted
    // representative inside each intersection, including all four bytes.
    // No assumption about frame adjacency, palette or alpha is required.
    template<class Convert>
    void update(unsigned y,unsigned end,std::uint8_t* dst,Convert convert,
                std::span<const std::uint32_t> old)const{
        if(old.empty()||old.back()!=height_||width_>4096||decode_policy.scalar)
            return render(y,end,dst,convert);
        if(y>=end||end>height_||ends_.empty()||ends_.back()!=height_)
            throw std::runtime_error("Invalid animation band");
        std::array<std::uint8_t,4*4096> line;
        const auto stride=std::size_t(width_)*4;
        auto prev=std::upper_bound(old.begin(),old.end(),y);
        for(auto it=std::upper_bound(ends_.begin(),ends_.end(),y);y<end;++it){
            convert(data_.data()+stride*(it-ends_.begin()),line.data(),width_);
            while(y<end&&y<*it){
                const auto stop=std::min({end,*it,*prev});
                auto* before=dst+stride*y;
                if(std::memcmp(before,line.data(),stride)){
                    auto [l,r]=changed(before,line.data(),stride);
                    for(auto j=y;j<stop;++j)
                        std::memcpy(dst+stride*j+l,line.data()+l,r-l);
                }
                y=stop;
                if(y==*prev)++prev;
            }
        }
    }
    // Independent bands may begin or end inside a repeated row group.
    // Convert the first row of each group once, then reuse its exact bytes.
    template<class Convert>
    void render(unsigned y,unsigned end,std::uint8_t* dst,Convert convert)const{
        if(y>=end||end>height_||ends_.empty()||ends_.back()!=height_)
            throw std::runtime_error("Invalid animation band");
        const auto stride=std::size_t(width_)*4;
        for(auto it=std::upper_bound(ends_.begin(),ends_.end(),y);y<end;++it){
            const auto* row=data_.data()+stride*(it-ends_.begin());
            auto* first=dst+stride*y;
            convert(row,first,width_);
            for(++y;y<std::min<unsigned>(*it,end);++y)
                std::memcpy(dst+stride*y,first,stride);
        }
    }
    std::size_t storage()const noexcept{return data_.capacity()+ends_.capacity()*sizeof(std::uint32_t);}
};
}
