#include "gif_playback.hpp"
#include "gif_palette.hpp"
#ifdef __APPLE__
#include "heif_parallel.hpp"
#endif
#ifdef CPV_ARM64
#include "arch/arm64/gif_blend.hpp"
#endif
#include "asset_pack.hpp"
#include <algorithm>
#include <cstring>
#include <limits>
#include <stdexcept>
#include <utility>
namespace cpv {
namespace {
using Byte=std::uint8_t;
void fill_pixels(Byte* p,std::size_t n,const std::array<Byte,4>& pixel) noexcept{
    if(pixel==std::array<Byte,4>{})std::fill_n(p,n*4,Byte{0});
    else for(std::size_t i=0;i<n;++i)std::copy_n(pixel.data(),4,p+4*i);
}
}
GifCanvas::GifCanvas(const Gif& g){
    if(g.frames.empty()||!g.width||!g.height||std::uint64_t(g.width)*g.height>pack::limit/4)
        throw std::runtime_error("GIF canvas dimensions");
    background_=g.background.value_or(Pixel{});
    // Viewer policy: a transparent first frame starts on a transparent
    // canvas; otherwise use the logical-screen global background.
    initial_=g.frames.front().transparent_index?Pixel{}:background_;
    canvas_={g.width,g.height,std::vector<Byte>(std::size_t(g.width)*g.height*4)};
    // The vector is already zero-initialised.
    if(initial_==Pixel{})blank_after_disposal_=true;
    else reset();
}
void GifCanvas::reset() noexcept{
    blank_after_disposal_=initial_==Pixel{};
    fill_pixels(canvas_.pixels.data(),canvas_.pixels.size()/4,initial_);
    pending_=GifDispose::unspecified;previous_.clear();x_=y_=w_=h_=0;
}
// The old rectangle is pending a transparent background disposal and
// the new rectangle will replace its entire area. Clear just the exposed
// borders, including the disjoint and containment cases.
void GifCanvas::clear_outside(const GifFrame& f) noexcept{
    const auto left=std::clamp(f.x,x_,x_+w_)-x_;
    const auto right=std::clamp(f.x+f.image.width,x_,x_+w_)-x_;
    const auto first=std::clamp(f.y,y_,y_+h_)-y_;
    const auto last=std::clamp(f.y+f.image.height,y_,y_+h_)-y_;
    auto* dst=canvas_.pixels.data()+4*(std::size_t(y_)*canvas_.width+x_);
    for(unsigned y=0;y<h_;++y){
        auto* row=dst+4*std::size_t(y)*canvas_.width;
        if(y<first||y>=last)std::memset(row,0,4*w_);
        else{
            if(left)std::memset(row,0,4*left);
            if(right<w_)std::memset(row+4*right,0,4*(w_-right));
        }
    }
}
void GifCanvas::dispose() noexcept{
    if(pending_==GifDispose::background||pending_==GifDispose::previous){
        for(std::uint32_t y=0;y<h_;++y){
            auto* dst=canvas_.pixels.data()+(std::size_t(y_+y)*canvas_.width+x_)*4;
            if(pending_==GifDispose::background)fill_pixels(dst,w_,clear_);
            else std::copy_n(previous_.data()+std::size_t(y)*w_*4,std::size_t(w_)*4,dst);
        }
    }
    pending_=GifDispose::unspecified;previous_.clear();
}
const Image& GifCanvas::show(const GifFrame& f){return draw(f,false);}
const Image& GifCanvas::draw(const GifFrame& f,bool verified){
    const auto w=f.image.width,h=f.image.height;
    const bool indexed=!f.indices.empty();
    const auto count=std::size_t(w)*h;
    if(!w||!h||f.x>canvas_.width||f.y>canvas_.height||w>canvas_.width-f.x||h>canvas_.height-f.y||
       (indexed?f.indices.size()!=count:f.image.pixels.size()!=count*4)||static_cast<unsigned>(f.dispose)>3)
        throw std::runtime_error("GIF canvas frame");
    bool opaque=true;
#ifdef CPV_ARM64
    const bool neon=w>=16&&!decode_policy.scalar;
    unsigned clearEntries=0;
    std::uint8_t skip=0;
#endif
    if(indexed){
        if(!f.image.pixels.empty()||f.palette.empty()||f.palette.size()>256||
           (!verified&&f.palette.size()<256&&*std::max_element(f.indices.begin(),f.indices.end())>=f.palette.size()))
            throw std::runtime_error("GIF indexed rectangle");
        for(const auto& color:f.palette){
            if(!color[3]){
#ifdef CPV_ARM64
                ++clearEntries;
                skip=static_cast<std::uint8_t>(&color-f.palette.data());
#endif
                opaque=false;
            }
            else if(color[3]!=255)throw std::runtime_error("GIF nonbinary palette alpha");
        }
    }
    // A decoded palette starts entirely opaque. Only its frame control
    // can introduce a zero alpha. Recovered pixels take the checked path.
    if(verified&&!indexed)opaque=!f.transparent_index;
    else
#ifdef CPV_ARM64
    if(neon&&!indexed)opaque=gif_detail::binary_opaque(f.image.pixels);
    else
#endif
    if(!indexed&&!gif_detail::opaque(f.image.pixels))for(std::size_t i=3;i<f.image.pixels.size();i+=4){
        if(f.image.pixels[i]==0)opaque=false;
        else if(f.image.pixels[i]!=255)throw std::runtime_error("GIF nonbinary alpha");
    }
    const auto save=f.dispose==GifDispose::previous?std::size_t(w)*h*4:0;
    // Reserve before disposal so allocation failure preserves the old frame.
    previous_.reserve(save);
    // An empty canvas after disposal means even transparent input pixels
    // can be written directly. A "previous" frame needs the actual old
    // pixels saved first, so it always follows the ordinary path.
    const bool replace=blank_after_disposal_&&pending_==GifDispose::background&&
                       !save&&count>=4096&&!decode_policy.scalar;
    if(replace)clear_outside(f);
    else dispose();
    previous_.resize(save);
    std::array<Pixel,256> cleared;
    if(replace&&indexed&&!opaque){
        for(std::size_t k=0;k<f.palette.size();++k)
            cleared[k]=f.palette[k][3]?f.palette[k]:Pixel{};
    }
    for(std::uint32_t y=0;y<h;++y){
        auto* dst=canvas_.pixels.data()+(std::size_t(f.y+y)*canvas_.width+f.x)*4;
        const auto offset=std::size_t(y)*w;
        if(save)std::copy_n(dst,std::size_t(w)*4,previous_.data()+std::size_t(y)*w*4);
        if(opaque){
            if(indexed){
                gif_detail::expand(f.indices.data()+offset,dst,w,f.palette);
            }else std::copy_n(f.image.pixels.data()+4*offset,4*w,dst);
            continue;
        }
        if(replace){
            if(indexed){
                gif_detail::expand(f.indices.data()+offset,dst,w,std::span(cleared).first(f.palette.size()));
            }else{
                const auto* src=f.image.pixels.data()+4*offset;
                unsigned x=0;
#ifdef CPV_ARM64
                for(;x+4<=w;x+=4){
                    const auto p=vld1q_u8(src+4*x);
                    const auto mask=vreinterpretq_u8_s32(vshrq_n_s32(vreinterpretq_s32_u8(p),31));
                    vst1q_u8(dst+4*x,vandq_u8(p,mask));
                }
#endif
                for(;x<w;++x){
                    std::uint32_t p;
                    std::memcpy(&p,src+4*x,4);
                    p&=0u-(p>>31);
                    std::memcpy(dst+4*x,&p,4);
                }
            }
            continue;
        }
        unsigned x=0;
#ifdef CPV_ARM64
        if(neon){
            if(!indexed){
                const auto* src=f.image.pixels.data()+4*offset;
                for(;x+16<=w;x+=16)gif_detail::overlay16(src+4*x,dst+4*x);
            }else if(clearEntries==1){
                x=gif_detail::indexed_overlay(f.indices.data()+offset,dst,w,f.palette,skip);
            }
        }
#endif
        for(;x<w;++x){
            const auto* pixel=indexed?f.palette[f.indices[offset+x]].data():f.image.pixels.data()+4*(offset+x);
            if(pixel[3])std::copy_n(pixel,4,dst+4*x);
        }
    }
    // A previous disposal restores the pre-frame state. A kept frame
    // invalidates the proof until the next full transparent clear.
    if(f.dispose!=GifDispose::previous)
        blank_after_disposal_=f.dispose==GifDispose::background&&initial_[3]==0&&
            (blank_after_disposal_||(w==canvas_.width&&h==canvas_.height));
    x_=f.x;y_=f.y;w_=w;h_=h;pending_=f.dispose;
    // Transparency in a later delta frame only skips source pixels.
    // It must not turn an opaque logical screen into a transparent one.
    // Preserve the initial screen policy: transparent animations clear to
    // transparent; opaque animations restore the GLOBAL background color.
    clear_=initial_[3]==0?Pixel{}:background_;
    return canvas_;
}
namespace {
// No previous pixels can affect a full-screen opaque replacement. Validate
// the complete sequence once before bypassing canvas disposal and resets.
bool independent(const Gif& g,bool verified){
    const auto pixels=std::uint64_t(g.width)*g.height;
    if(!pixels||pixels>pack::limit/4||g.frames.empty())return false;
    auto opaque=[&](const GifFrame& f){
        if(f.stream||f.x||f.y||f.image.width!=g.width||f.image.height!=g.height||
           static_cast<unsigned>(f.dispose)>3)return false;
        if(verified&&!f.transparent_index)return true;
        if(f.indices.empty())return f.image.pixels.size()==pixels*4&&gif_detail::opaque(f.image.pixels);
        if(!f.image.pixels.empty()||f.indices.size()!=pixels||f.palette.empty()||f.palette.size()>256)
            return false;
        if(f.palette.size()<256&&*std::max_element(f.indices.begin(),f.indices.end())>=f.palette.size())
            return false;
        return std::all_of(f.palette.begin(),f.palette.end(),[](auto p){return p[3]==255;});
    };
#ifdef __APPLE__
    // A short opaque animation can have several MiB of resident BGRA.
    // Check independent rectangles in parallel while their decoder
    // workers are still hot. Never trust a caller's transparency hints.
    if(!verified&&!decode_policy.scalar&&g.frames.size()>=3&&pixels>=65536&&
       std::uint64_t(g.frames.size())*pixels>=(2u<<20)&&
       std::all_of(g.frames.begin(),g.frames.end(),[](const GifFrame& f){
           return !f.x&&!f.y&&!f.stream&&f.indices.empty()&&!f.transparent_index;
       })){
        std::atomic<bool> valid{true};
        heif_parallel_for<true>(0,g.frames.size(),arm_decode_capacity(),[&](std::size_t i){
            if(!opaque(g.frames[i]))valid.store(false,std::memory_order_relaxed);
        });
        return valid.load(std::memory_order_relaxed);
    }
#endif
    return std::all_of(g.frames.begin(),g.frames.end(),opaque);
}
}
void GifPlayback::present(std::size_t i){
    const auto& f=gif_.frames[i];
    if(f.stream)canvas_->show(expand_gif_rectangle(f));
    else if(canvas_)canvas_->draw(f,verified_);
    else if(!f.indices.empty()){
#ifdef __APPLE__
        if(!repeated_.empty() && repeated_[i]){
            expanded_=repeated_[i];source_=i;
            index_=i;
            return;
        }
#endif
        // Never overwrite pixels retained by the window server. Recycle
        // one spare buffer for the usual old/new pair of visible frames.
        if(!expanded_||expanded_.use_count()!=1){
#ifdef __APPLE__
            if(spare_&&spare_.use_count()==1){
                expanded_.swap(spare_);
                std::swap(source_,spareSource_);
            }
            else
#endif
            {
                auto next=std::make_shared<Image>();
                next->width=gif_.width;next->height=gif_.height;
                bool painted=false;
#if defined(__APPLE__) && defined(CPV_ARM64)
                painted=gif_detail::append_rows(f.indices,next->pixels,gif_.width,f.palette);
#endif
                if(!painted)next->pixels.resize(f.indices.size()*4);
#ifdef __APPLE__
                if(repeated_.empty()&&next->pixels.size()<=reuseLimit){
                    spare_=std::move(expanded_);
                    spareSource_=source_;
                }
#endif
                expanded_=std::move(next);
#if defined(__APPLE__) && defined(CPV_ARM64)
                if(painted){
                    if(!repeated_.empty())repeated_[i]=expanded_;
                    source_=index_=i;
                    return;
                }
#endif
                source_=~std::size_t{};
            }
        }
        const auto n=f.indices.size();
        // Only an exclusively owned surface from an independent,
        // indexed frame with the very same colours can be patched.
        // Remember its source even across BGRA frames and spare swaps.
        const auto* before=source_<gif_.frames.size()?&gif_.frames[source_]:nullptr;
        const bool patch=before&&n>=16384&&!decode_policy.scalar&&
            before->indices.size()==n&&before->palette==f.palette;
        auto paint=[&](std::size_t begin,std::size_t end){
            if(patch){
                auto* old=before->indices.data();
                auto* in=f.indices.data();
                // Compare whole strips for static areas, then narrow
                // changed strips to cache-line sized spans.
                while(begin<end){
                    const auto stop=std::min(end,begin+4096);
                    if(std::memcmp(old+begin,in+begin,stop-begin)){
                        // Coalesce adjacent dirty spans. This keeps sparse
                        // changes cheap and pays the SIMD palette setup just
                        // once for a run of fully replaced pixels.
                        auto first=stop;
                        auto flush=[&](std::size_t x){
                            if(first<x)gif_detail::expand(in+first,expanded_->pixels.data()+4*first,x-first,f.palette);
                            first=stop;
                        };
                        auto x=begin;
#if defined(__APPLE__) && defined(CPV_ARM64)
                        // Skip larger intact regions first. Checking four
                        // strips at once avoids eight horizontal reductions
                        // on the static background of a moving sprite.
                        while(stop-x>=512&&!std::memcmp(in+x,old+x,512))x+=512;
                        std::size_t dirtyEnd=stop;
                        while(dirtyEnd-x>=512&&!std::memcmp(in+dirtyEnd-512,old+dirtyEnd-512,512))
                            dirtyEnd-=512;
                        // Test four groups at once. Skip common prefixes
                        // and suffixes of each dirty region in units of
                        // sixteen indices, keeping adjacent spans together.
                        for(;x+64<=dirtyEnd;x+=64){
                            auto a=vld1q_u8_x4(old+x),b=vld1q_u8_x4(in+x);
                            auto diff=veorq_u8(a.val[0],b.val[0]);
                            for(unsigned k=1;k<4;++k)diff=vorrq_u8(diff,veorq_u8(a.val[k],b.val[k]));
                            if(!vmaxvq_u8(diff)){flush(x);continue;}
                            // If even one lane differs in all four groups,
                            // every group needs repainting. Keep a dense
                            // replacement in one range without four branches.
                            auto any=vceqq_u8(a.val[0],b.val[0]);
                            for(unsigned k=1;k<4;++k)any=vorrq_u8(any,vceqq_u8(a.val[k],b.val[k]));
                            if(vminvq_u8(any)==0){
                                if(first==stop)first=x;
                                continue;
                            }
                            for(unsigned k=0;k<4;++k){
                                if(vminvq_u8(vceqq_u8(a.val[k],b.val[k]))==255)flush(x+16*k);
                                else if(first==stop)first=x+16*k;
                            }
                        }
                        // The suffix is unchanged, but dirty spans must
                        // still end at the last compared index.
                        const auto limit=dirtyEnd;
#else
                        const auto limit=stop;
#endif
                        for(;x<limit;){
                            const auto count=std::min<std::size_t>(128,limit-x);
                            if(std::memcmp(old+x,in+x,count)){
                                if(first==stop)first=x;
                            }else flush(x);
                            x+=count;
                        }
                        flush(limit);
                    }
                    begin=stop;
                }
            }else gif_detail::expand_rows(f.indices.data()+begin,expanded_->pixels.data()+4*begin,
                                           end-begin,gif_.width,f.palette);
        };
#ifdef __APPLE__
        // Full opaque replacements have no read dependency on the previous
        // canvas. Share the existing dispatch pool without expanding the
        // retained frames or launching helper threads for small rectangles.
        if(n>=256u*1024u&&!decode_policy.scalar&&!decode_policy.serial){
            const auto chunks=std::min<std::size_t>(8,(n+65535)/65536);
            heif_parallel_for<true>(0,chunks,4,[&](std::size_t part){
                const auto begin=n*part/chunks,end=n*(part+1)/chunks;
                paint(begin,end);
            });
        }else
#endif
        paint(0,n);
        source_=i;
#ifdef __APPLE__
        if(!repeated_.empty())repeated_[i]=expanded_;
#endif
    }
    index_=i;
}
GifPlayback::GifPlayback(Gif g):GifPlayback(std::move(g),false){}
GifPlayback::GifPlayback(PreparedGif&& g)
    :GifPlayback(std::move(g.movie_),g.verified_&&!decode_policy.scalar){}
GifPlayback::GifPlayback(Gif&& g,bool verified):gif_(std::move(g)),verified_(verified){
    if(!independent(gif_,verified_))canvas_.emplace(gif_);
    present(0);
    // Single-frame GIF is static even with an explicit infinite loop.
    if(gif_.frames.size()==1)finished_=true;
}
std::uint32_t GifPlayback::delay_ms() const noexcept{
    // Browser-style viewer policy: 0/1 centisecond -> 100 ms, otherwise
    // preserve encoded centiseconds. Do not wait for user-input flag.
    auto cs=gif_.frames[index_].delay_cs;
    return cs<2?100u:10u*cs;
}
bool GifPlayback::advance(){
    if(finished_)return false;
    if(index_+1<gif_.frames.size()){
        present(index_+1);return true;
    }
    if(completed_!=std::numeric_limits<std::uint64_t>::max())++completed_;
    const auto count=gif_.loop_count;
    // NETSCAPE loop count means additional repeats after the first pass.
    if(!count||(*count&&completed_>=std::uint64_t(*count)+1)){
        finished_=true;return false;
    }
#ifdef __APPLE__
    // Cache only independent full-canvas replacements and only from the
    // second pass, when there will be at least one further loop. Longer
    // sequences retain the single spare instead of cycling through a cache.
    if(completed_==1&&!canvas_&&(!*count||*count>1)&&!decode_policy.scalar){
        const auto indexed=std::count_if(gif_.frames.begin(),gif_.frames.end(),
            [](const GifFrame& f){return !f.indices.empty();});
        const auto pixels=std::uint64_t(gif_.width)*gif_.height;
        if(indexed&&pixels&&std::uint64_t(indexed)<=reuseLimit/4/pixels){
            repeated_.resize(gif_.frames.size());
            spare_.reset();
        }
    }
#endif
    if(canvas_)canvas_->reset();
    present(0);return true;
}
}
