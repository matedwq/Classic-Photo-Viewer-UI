#include "decode_policy.hpp"
#include "webp_playback.hpp"
#include <algorithm>
#include <limits>
#include <stdexcept>
#include <utility>
namespace cpv {
WebpPlayback::WebpPlayback(WebpAnimation a):animation_(std::move(a)){
    if(animation_.frames.empty())throw std::runtime_error("WebP playback no frames");
    // A complete sequence of independent, retained frames needs no second
    // canvas. Replacement overwrites every pixel after disposal, including
    // hidden RGB. Streaming and partial rectangles still use WebpCanvas.
    const auto w=animation_.width,h=animation_.height;
    const bool direct=animation_.ranges.empty()&&w&&h&&std::uint64_t(w)*h<=(64u<<20)&&
        std::all_of(animation_.frames.begin(),animation_.frames.end(),[&](const auto& f){
            return !f.x&&!f.y&&f.image.width==w&&f.image.height==h&&
                   (f.image.pixels.size()==std::size_t(w)*h*4||f.rows.matches(f.image))&&(f.no_blend||!f.alpha_hint);
        });
    if(!direct)canvas_.emplace(w,h);
#if defined(__APPLE__) && defined(CPV_ARM64)
    // The Apple surface renderer can use complete row runs from
    // frame zero. image() still materialises exact BGRA on demand.
    direct_=compact_rows()!=nullptr;
#endif
    show(0);
    // One displayed frame is static, even when the loop field is zero.
    finished_=animation_.frames.size()==1;
}
std::uint32_t WebpPlayback::delay_ms() const noexcept{
    // Same timer floor as APNG. ANMF's 24-bit duration is otherwise exact.
    return std::max(10u,animation_.frames[index_].duration_ms);
}
void WebpPlayback::show(std::size_t index){
    const auto& f=animation_.frames[index];
    if(!canvas_){
        if(f.image.pixels.empty()){
            if(direct_)expanded_.width=0;
            else f.rows.expand(expanded_,compact_rows());
        }
        return;
    }
    if(animation_.ranges.empty()){
        canvas_->show(f);
        return;
    }
    auto frame=f;
    if(!animation_.source)throw std::runtime_error("WebP missing source");
    frame.image=upcoming_.valid()?upcoming_.get():decode_webp_frame(*animation_.source,animation_.ranges.at(index));
    canvas_->show(std::move(frame));
    // Only predecode the next independent rectangle. Never dispatch canvas
    // updates or borrow this object's storage across a move or a window close.
    auto next=index+1;
    if(next==animation_.frames.size()){
        if(animation_.loop_count&&completed_+1>=animation_.loop_count)return;
        next=0;
    }
    const auto range=animation_.ranges.at(next);
    if(!decode_policy.serial&&std::uint64_t(range.width)*range.height<=2*1024*1024){
        try{
            upcoming_=std::async(std::launch::async,[data=animation_.source,range,policy=decode_policy]{
                ScopedDecodePolicy scope(policy);
                return decode_webp_frame(*data,range);
            });
        }catch(const std::system_error&){ /* Thread unavailable. Decode at presentation. */ }
    }
}
bool WebpPlayback::advance(){
    if(finished_)return false;
    if(index_+1<animation_.frames.size()){
        show(index_+1);++index_;return true;
    }
    if(completed_!=std::numeric_limits<std::uint64_t>::max())++completed_;
    if(animation_.loop_count&&completed_>=animation_.loop_count){
        // Preserve the last visible canvas, including pending disposal.
        finished_=true;return false;
    }
    if(canvas_)canvas_->reset();
    show(0);index_=0;return true;
}
}
