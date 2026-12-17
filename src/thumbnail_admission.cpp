#include "thumbnail_admission.hpp"
#include <algorithm>
#include <utility>

namespace cpv {
ThumbnailPermit::~ThumbnailPermit(){if(owner_)owner_->release();}
ThumbnailPermit::ThumbnailPermit(ThumbnailPermit&& other) noexcept:owner_(std::exchange(other.owner_,nullptr)){}
ThumbnailPermit& ThumbnailPermit::operator=(ThumbnailPermit&& other) noexcept{
    if(this!=&other){if(owner_)owner_->release();owner_=std::exchange(other.owner_,nullptr);}return *this;
}
ThumbnailAdmission::ThumbnailAdmission(std::size_t workers,std::size_t queue_limit):workers_(workers),queue_limit_(queue_limit){
    if(!workers||workers>2||queue_limit>8)
        throw ThumbnailError(ThumbnailFailure::budget,"Thumbnail concurrency configuration");
}
ThumbnailPermit ThumbnailAdmission::acquire(std::chrono::milliseconds timeout,ThumbnailCancellation cancellation){
    cancellation.check();
    if(timeout<std::chrono::milliseconds::zero()||timeout>std::chrono::seconds(30))
        throw ThumbnailError(ThumbnailFailure::budget,"Thumbnail queue deadline configuration");
    const auto deadline=std::chrono::steady_clock::now()+timeout;
    std::unique_lock lock(mutex_);
    if(active_<workers_&&waiting_.empty()){
        peak_active_=std::max(peak_active_,++active_);return ThumbnailPermit(this);
    }
    if(waiting_.size()>=queue_limit_)
        throw ThumbnailError(ThumbnailFailure::busy,"Thumbnail host queue is full");
    const int marker=0;waiting_.push_back(&marker);
    peak_waiting_=std::max(peak_waiting_,waiting_.size());
    try{
        for(;;){
            lock.unlock();cancellation.check();lock.lock();
            if(waiting_.front()==&marker&&active_<workers_){
                waiting_.pop_front();peak_active_=std::max(peak_active_,++active_);
                lock.unlock();changed_.notify_all();return ThumbnailPermit(this);
            }
            const auto now=std::chrono::steady_clock::now();
            if(now>=deadline)throw ThumbnailError(ThumbnailFailure::timeout,"Thumbnail host queue deadline");
            changed_.wait_until(lock,std::min(deadline,now+std::chrono::milliseconds(25)));
        }
    }catch(...){
        if(!lock.owns_lock())lock.lock();
        std::erase(waiting_,static_cast<const void*>(&marker));
        lock.unlock();changed_.notify_all();throw;
    }
}
ThumbnailPermit ThumbnailAdmission::try_acquire_spare(){
    std::lock_guard lock(mutex_);
    if(active_>=workers_||!waiting_.empty())return {};
    peak_active_=std::max(peak_active_,++active_);
    return ThumbnailPermit(this);
}
void ThumbnailAdmission::release() noexcept{
    {std::lock_guard lock(mutex_);--active_;}changed_.notify_all();
}
ThumbnailAdmissionStats ThumbnailAdmission::stats() const{
    std::lock_guard lock(mutex_);return {active_,waiting_.size(),peak_active_,peak_waiting_};
}
} // namespace cpv
