#include "apng_playback.hpp"
#include "asset_pack.hpp"
#include <algorithm>
#include <limits>
#include <stdexcept>
#include <utility>
namespace cpv {
ApngPlayback::ApngPlayback(Apng animation):animation_(std::move(animation)){
    if(animation_.frames.empty())throw std::runtime_error("APNG no frames");
    // Poster is not part of animation. Release it once playback begins.
    animation_.poster={};
    // Every full SOURCE frame already owns its display pixels. Disposal
    // cannot affect the next such frame, including at loop boundaries.
    const auto w=animation_.width,h=animation_.height;
    if(w&&h&&std::uint64_t(w)*h<=pack::limit/4 &&
       std::all_of(animation_.frames.begin(),animation_.frames.end(),[=](const ApngFrame& f){
           return f.blend==ApngBlend::source && !f.x && !f.y &&
               f.image.width==w && f.image.height==h && (f.image.pixels.size()==std::size_t(w)*h*4||f.rows.matches(f.image)) &&
               unsigned(f.dispose)<=2;
       })){
        const auto& first=animation_.frames.front();
        if(first.image.pixels.empty())first.rows.expand(expanded_);
        return;
    }
    canvas_.emplace(w,h);
    canvas_->show(animation_.frames.front());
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
        if(canvas_)canvas_->show(animation_.frames[index_+1]);
        else if(const auto& f=animation_.frames[index_+1];f.image.pixels.empty())f.rows.expand(expanded_);
        ++index_;return true;
    }
    if(completed_!=std::numeric_limits<std::uint64_t>::max())++completed_;
    if(animation_.plays&&completed_>=animation_.plays){finished_=true;return false;}
    if(canvas_){canvas_->reset();canvas_->show(animation_.frames.front());}
    else if(const auto& f=animation_.frames.front();f.image.pixels.empty())f.rows.expand(expanded_);
    index_=0;return true;
}
}
