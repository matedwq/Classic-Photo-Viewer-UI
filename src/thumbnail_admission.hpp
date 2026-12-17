#pragma once
#include "thumbnail_core.hpp"
#include <chrono>
#include <condition_variable>
#include <deque>
#include <mutex>

namespace cpv {
class ThumbnailAdmission;
class ThumbnailPermit {
    ThumbnailAdmission* owner_{};
    explicit ThumbnailPermit(ThumbnailAdmission* owner):owner_(owner){}
    friend class ThumbnailAdmission;
public:
    ThumbnailPermit()=default;
    explicit operator bool() const noexcept{return owner_!=nullptr;}
    ~ThumbnailPermit();
    ThumbnailPermit(const ThumbnailPermit&)=delete;
    ThumbnailPermit& operator=(const ThumbnailPermit&)=delete;
    ThumbnailPermit(ThumbnailPermit&& other) noexcept;
    ThumbnailPermit& operator=(ThumbnailPermit&& other) noexcept;
};
struct ThumbnailAdmissionStats {std::size_t active{},waiting{},peak_active{},peak_waiting{};};
// Per-host bounded FIFO: two decodes and up to eight waiters by default. Waiting
// requests retain only their supplied COM stream, not a decoded/input buffer.
class ThumbnailAdmission {
    mutable std::mutex mutex_;
    std::condition_variable changed_;
    const std::size_t workers_,queue_limit_;
    std::size_t active_{},peak_active_{},peak_waiting_{};
    std::deque<const void*> waiting_;
    void release() noexcept;
    friend class ThumbnailPermit;
public:
    explicit ThumbnailAdmission(std::size_t workers=2,std::size_t queue_limit=8);
    ThumbnailAdmission(const ThumbnailAdmission&)=delete;
    ThumbnailAdmission& operator=(const ThumbnailAdmission&)=delete;
    ThumbnailPermit acquire(std::chrono::milliseconds timeout=std::chrono::seconds(5),
        ThumbnailCancellation cancellation={});
    // Never queue a helper behind a request that already owns a permit.
    ThumbnailPermit try_acquire_spare();
    ThumbnailAdmissionStats stats() const;
};
} // namespace cpv
