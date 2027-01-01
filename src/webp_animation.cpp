#include "webp_animation.hpp"
#include <stdexcept>
#include <utility>
#include <numeric>
#include "heif_parallel.hpp"
namespace cpv {
static WebpAnimation prepare(std::span<const std::uint8_t> bytes,bool streaming,std::vector<std::uint8_t>* owned=nullptr,bool compact=false){
    auto parsed=streaming?parse_webp_for_display(bytes,true):parse_webp(bytes);
    if(!parsed.animated||parsed.frames.empty())throw std::runtime_error("WebP animation required");
    constexpr std::uint64_t budget=128u*1024u*1024u;
    std::uint64_t retained=0;
    // Reject oversized aggregate decoded data before decoding any frame.
    for(const auto& f:parsed.frames){
        const auto n=std::uint64_t(f.width)*f.height*4;
        if(n>budget||(!streaming&&n>budget-retained))throw std::runtime_error("WebP animation rectangle budget");
        retained+=n;
    }
    WebpAnimation out{parsed.width,parsed.height,parsed.background_bgra,parsed.loop_count,{}};
    // ANMF rectangles have separate bitstreams. Retain ordering for
    // presentation and disposal. Bound additional decoder scratch for
    // large frames, and avoid thread startup for short animations.
    out.partial=parsed.partial;
    out.frames.resize(parsed.frames.size());
    // For long viewer timelines, transfer the original source before
    // expanding dozens of rectangles. Keep damaged-prefix recovery eager.
    if(retained>budget||(compact&&!parsed.partial&&parsed.frames.size()>12&&retained>(32u<<20))){
        if(owned)out.source=std::make_shared<const std::vector<std::uint8_t>>(std::move(*owned));
        else out.source=std::make_shared<const std::vector<std::uint8_t>>(bytes.begin(),bytes.end());
        out.ranges=std::move(parsed.frames);
        for(std::size_t i=0;i<out.ranges.size();++i){
            const auto& f=out.ranges[i];
            out.frames[i]={{},f.x,f.y,f.duration_ms,f.dispose_background,f.no_blend,f.codec,f.alpha_hint};
        }
        return out;
    }
    // Only the viewer consumes compact rows directly. Eager callers
    // need owned pixels, so let the same parallel workers produce them.
    compact=compact&&!parsed.partial&&retained>=(24u<<20)&&parsed.frames.size()>=4&&
        std::all_of(parsed.frames.begin(),parsed.frames.end(),[&](const auto& f){
            return !f.x&&!f.y&&f.width==parsed.width&&f.height==parsed.height&&
                   (f.no_blend||!f.alpha_hint);
        });
    auto decode=[&](std::size_t i){
        const auto& f=parsed.frames[i];
        auto& frame=out.frames[i];
        frame={{},f.x,f.y,f.duration_ms,f.dispose_background,f.no_blend,f.codec,f.alpha_hint};
#ifdef CPV_ARM64
        bool pack=compact&&i;
        // Include the first full, lossless replacement. Playback can
        // seed the reusable expansion buffer with it and patch the next
        // frame against those same bytes, including on a loop boundary.
        if(compact&&f.codec==WebpCodec::vp8l)pack=true;
        frame.image=decode_webp_frame(bytes,f,pack?&frame.rows:nullptr);
        if(pack&&!frame.image.pixels.empty())frame.rows.pack(frame.image);
#else
        frame.image=decode_webp_frame(bytes,f,compact&&i?&frame.rows:nullptr);
        if(compact&&i&&!frame.image.pixels.empty())frame.rows.pack(frame.image);
#endif
    };
    if(parsed.partial){
        // The last complete ANMF range may itself contain damaged entropy.
        // Keep the decoded prefix in timeline order. Later frames can depend
        // on the damaged rectangle, so never skip over it.
        for(std::size_t i=0;i<parsed.frames.size();++i){
            try{decode(i);}
            catch(const std::runtime_error&){
                if(!i)throw;
                out.frames.resize(i);
                break;
            }
        }
        return out;
    }
    unsigned workers=retained>=2*1024*1024&&parsed.frames.size()>=3?3:1;
    if(workers>1&&parsed.frames.size()>=4){
        // More independent frames can share the same 32 MiB scratch
        // allowance on six-core machines. Keep large rectangles bounded.
        const auto largest=std::max_element(parsed.frames.begin(),parsed.frames.end(),[](const auto& a,const auto& b){
            return std::uint64_t(a.width)*a.height<std::uint64_t(b.width)*b.height;
        });
        workers=std::uint64_t(largest->width)*largest->height<=(8u<<20)/6 ? 6u:4u;
    }
    // Keep large rectangles serial. At most 32 MiB of simultaneous
    // output within the existing 128 MiB retained-frame budget.
    for(const auto& f:parsed.frames)if(std::uint64_t(f.width)*f.height>2*1024*1024)workers=1;
    std::vector<std::size_t> order;
    try{
        // Start the largest independent rectangles first on heterogeneous
        // cores. Keep the poster first and keep all writes in timeline slots.
        // Missing data still cuts the result at the first undecoded slot.
#if defined(__APPLE__) && defined(CPV_ARM64)
        if(workers>1&&!decode_policy.serial&&!decode_policy.scalar&&parsed.frames.size()>workers){
            auto area=[&](std::size_t i){
                const auto& f=parsed.frames[i];
                return std::uint64_t(f.width)*f.height;
            };
            order.resize(parsed.frames.size());
            std::iota(order.begin(),order.end(),std::size_t(0));
            std::stable_sort(order.begin()+1,order.end(),[&](auto a,auto b){return area(a)>area(b);});
        }
#endif
        heif_parallel_for<true>(0,parsed.frames.size(),workers,[&](std::size_t i){
            decode(order.empty()?i:order[i]);
        });
    }catch(const std::runtime_error&){
        // A valid RIFF directory does not guarantee valid entropy. Workers
        // join before the exception escapes. When large frames ran ahead,
        // recover any unstarted earlier rectangles up to the damaged one.
        if(streaming&&!order.empty()){
            for(std::size_t i=0;i<out.frames.size();++i){
                const auto& f=out.frames[i];
                if(!f.image.pixels.empty()||f.rows.matches(f.image))continue;
                try{decode(i);}catch(const std::runtime_error&){break;}
            }
        }
#ifdef CPV_ARM64
        const auto& first=out.frames.front();
        if(!streaming||(first.image.pixels.empty()&&!first.rows.matches(first.image)))throw;
#else
        if(!streaming||out.frames.front().image.pixels.empty())throw;
#endif
        auto stop=std::find_if(out.frames.begin(),out.frames.end(),
            [](const auto& f){return f.image.pixels.empty()&&!f.rows.matches(f.image);});
        if(stop==out.frames.end())throw;
        out.frames.erase(stop,out.frames.end());
        out.partial=true;
        out.loop_count=1;
    }
    return out;
}
WebpAnimation prepare_webp_playback(std::span<const std::uint8_t> bytes){return prepare(bytes,true);}
WebpAnimation prepare_webp_playback(std::vector<std::uint8_t>&& bytes){return prepare(bytes,true,&bytes);}
WebpAnimation prepare_webp_viewer(std::vector<std::uint8_t>&& bytes){return prepare(bytes,true,&bytes,true);}
WebpAnimation decode_webp_animation(std::span<const std::uint8_t> bytes){return prepare(bytes,false);}
}
