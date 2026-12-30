#pragma once
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>
#include <utility>

namespace cpv::mac {
// Only the serial presentation worker takes storage. Core Graphics can
// release a provider on any thread, even after the user changed files.
class AnimationBuffers {
    using Byte=std::uint8_t;
    struct Storage {
        std::unique_ptr<Byte[]> pixels;
        std::vector<std::uint32_t> ends;
        unsigned width{};
        explicit Storage(std::size_t n):pixels(std::make_unique_for_overwrite<Byte[]>(n)){}
    };
    struct Slot {
        const std::size_t size;
        std::atomic<Storage*> spare{nullptr};
        explicit Slot(std::size_t n):size(n){}
        ~Slot(){delete spare.load(std::memory_order_relaxed);}
    };
    std::shared_ptr<Slot> current_;
public:
    class Frame {
        std::weak_ptr<Slot> slot_;
        std::unique_ptr<Storage> storage_;
    public:
        Frame(const std::shared_ptr<Slot>& slot,std::size_t n):slot_(slot){
            if(slot)storage_.reset(slot->spare.exchange(nullptr,std::memory_order_acquire));
            if(!storage_)storage_=std::make_unique<Storage>(n);
        }
        Byte* data()noexcept{
            storage_->ends.clear();
            return storage_->pixels.get();
        }
        // The pixels and their exact row boundaries travel through the
        // same atomic slot. No pointers into a decoder survive an advance.
        template<class Rows,class Draw>
        Byte* render(const Rows& rows,Draw draw){
            auto& s=*storage_;
            auto ends=std::move(s.ends);
            s.ends.clear(); // a failed or interrupted draw has no reusable runs
            if(s.width!=rows.width())ends.clear();
            draw(s.pixels.get(),std::as_const(ends));
            const auto next=rows.ends();
            if(!slot_.expired()&&next.size()<=4096&&rows.width()<=4096){
                ends.assign(next.begin(),next.end());
                s.ends=std::move(ends);
                s.width=rows.width();
            }
            return s.pixels.get();
        }
        ~Frame(){
            // This runs from the provider's final release. A picture
            // retained by the UI or by a fitted view cannot be recycled.
            if(auto slot=slot_.lock()){
                Storage* empty=nullptr;
                auto* p=storage_.release();
                if(!slot->spare.compare_exchange_strong(empty,p,
                      std::memory_order_release,std::memory_order_relaxed))
                    delete p;
            }
        }
    };
    // At most one unused surface per open animation. A raw write
    // always invalidates the row layout, even at the same byte count.
    static std::unique_ptr<Frame> acquire(AnimationBuffers* stream,std::size_t n){
        if(!stream||n<(256u<<10)||n>(8u<<20))
            return std::make_unique<Frame>(nullptr,n);
        if(!stream->current_||stream->current_->size!=n)
            stream->current_=std::make_shared<Slot>(n);
        return std::make_unique<Frame>(stream->current_,n);
    }
};
}
