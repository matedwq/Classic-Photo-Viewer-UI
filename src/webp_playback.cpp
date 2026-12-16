#include "webp_playback.hpp"
#include <algorithm>
#include <limits>
#include <stdexcept>
#include <utility>
namespace cpv {
WebpPlayback::WebpPlayback(WebpAnimation a):animation_(std::move(a)),
    canvas_(animation_.width,animation_.height){
    if(animation_.frames.empty())throw std::runtime_error("WebP playback no frames");
    canvas_.show(animation_.frames.front());
    // One displayed frame is static, even when the loop field is zero.
    finished_=animation_.frames.size()==1;
}
std::uint32_t WebpPlayback::delay_ms() const noexcept{
    // Same timer floor as APNG. ANMF's 24-bit duration is otherwise exact.
    return std::max(10u,animation_.frames[index_].duration_ms);
}
bool WebpPlayback::advance(){
    if(finished_)return false;
    if(index_+1<animation_.frames.size()){
        canvas_.show(animation_.frames[index_+1]);++index_;return true;
    }
    if(completed_!=std::numeric_limits<std::uint64_t>::max())++completed_;
    if(animation_.loop_count&&completed_>=animation_.loop_count){
        // Preserve the last visible canvas, including pending disposal.
        finished_=true;return false;
    }
    canvas_.reset();canvas_.show(animation_.frames.front());index_=0;return true;
}
}
