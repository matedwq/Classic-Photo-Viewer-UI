#pragma once
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>

namespace cpv::mac {
// Only the serial presentation worker takes storage. Core Graphics can
// release a provider on any thread, even after the user changed files.
class AnimationBuffers {
    using Byte=std::uint8_t;
    struct Slot {
        const std::size_t size;
        std::atomic<Byte*> spare{nullptr};
        explicit Slot(std::size_t n):size(n){}
        ~Slot(){delete[] spare.load(std::memory_order_relaxed);}
    };
    std::shared_ptr<Slot> current_;
public:
    class Frame {
        std::weak_ptr<Slot> slot_;
        std::unique_ptr<Byte[]> pixels_;
    public:
        Frame(const std::shared_ptr<Slot>& slot,std::size_t n):slot_(slot){
            if(slot)pixels_.reset(slot->spare.exchange(nullptr,std::memory_order_acquire));
            if(!pixels_)pixels_=std::make_unique_for_overwrite<Byte[]>(n);
        }
        Byte* data()const noexcept{return pixels_.get();}
        ~Frame(){
            // This runs from the provider's final release. A picture
            // retained by the UI or by a fitted view cannot be recycled.
            if(auto slot=slot_.lock()){
                Byte* empty=nullptr;
                auto* p=pixels_.release();
                if(!slot->spare.compare_exchange_strong(empty,p,
                      std::memory_order_release,std::memory_order_relaxed))
                    delete[] p;
            }
        }
    };
    // At most one unused surface per open animation. All output pixels
    // must be written before creating a new provider over these bytes.
    static std::unique_ptr<Frame> acquire(AnimationBuffers* stream,std::size_t n){
        if(!stream||n<(256u<<10)||n>(8u<<20))
            return std::make_unique<Frame>(nullptr,n);
        if(!stream->current_||stream->current_->size!=n)
            stream->current_=std::make_shared<Slot>(n);
        return std::make_unique<Frame>(stream->current_,n);
    }
};
}
