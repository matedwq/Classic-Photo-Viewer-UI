#include "webp_playback.hpp"
#include <algorithm>
#include <limits>
#include <stdexcept>
#include <utility>
namespace cpv {
WebpPlayback::WebpPlayback(WebpAnimation a):animation_(std::move(a)),
    canvas_(animation_.width,animation_.height){
    if(animation_.frames.empty())throw std::runtime_error("WebP playback no frames");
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
    if(animation_.ranges.empty()){
        canvas_.show(f);
        return;
    }
    auto frame=f;
    frame.image=decode_webp_frame(animation_.source,animation_.ranges.at(index));
    canvas_.show(frame);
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
    canvas_.reset();show(0);index_=0;return true;
}
}
