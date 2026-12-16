#include "apng_playback.hpp"
#include <algorithm>
#include <limits>
#include <stdexcept>
#include <utility>
namespace cpv {
ApngPlayback::ApngPlayback(Apng animation):animation_(std::move(animation)),canvas_(animation_.width,animation_.height){
    if(animation_.frames.empty())throw std::runtime_error("APNG no frames");
    // Poster is not part of animation. Release it once playback begins.
    animation_.poster={};
    canvas_.show(animation_.frames.front());
}
std::uint32_t ApngPlayback::delay_ms() const noexcept{
    const auto& f=animation_.frames[index_];
    const unsigned den=f.delay_den?f.delay_den:100;
    // ceil rational duration, avoiding early presentation. Windows timer
    // minimum 10 ms; zero delays are intentionally clamped to this floor.
    return std::max(10u,(1000u*f.delay_num+den-1)/den);
}
bool ApngPlayback::advance(){
    if(finished_)return false;
    if(index_+1<animation_.frames.size()){
        canvas_.show(animation_.frames[index_+1]);++index_;return true;
    }
    if(completed_!=std::numeric_limits<std::uint64_t>::max())++completed_;
    if(animation_.plays&&completed_>=animation_.plays){finished_=true;return false;}
    canvas_.reset();canvas_.show(animation_.frames.front());index_=0;return true;
}
}
