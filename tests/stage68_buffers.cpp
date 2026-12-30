#include "animation_buffers.hpp"
#include <array>
#include <cstring>
#include <thread>
#include <stdexcept>
using cpv::mac::AnimationBuffers;
int main(){
    constexpr std::size_t n=1920u*1080*4;
    auto a=AnimationBuffers::acquire(nullptr,n);
    {
        AnimationBuffers buffers;
        auto b=AnimationBuffers::acquire(&buffers,n);
        auto* first=b->data();
        std::memset(first,101,n);
        auto held=AnimationBuffers::acquire(&buffers,n);
        std::memset(held->data(),44,n);
        std::thread release([image=std::move(b)]()mutable{image.reset();});
        release.join();
        a=AnimationBuffers::acquire(&buffers,n);
        if(a->data()!=first||a->data()==held->data())throw std::logic_error("Wrong buffer");
        auto other=AnimationBuffers::acquire(&buffers,2*n);
        auto resized=AnimationBuffers::acquire(&buffers,n/2);
        std::memset(resized->data(),2,n/2);
        std::memset(other->data(),3,n*2);
        for(std::size_t i=0;i<n;++i)
            if(held->data()[i]!=44)throw std::logic_error("Live provider overwritten");
        std::array<std::thread,3> tasks;
        // Providers of the same size may be released concurrently.
        for(auto& t:tasks){
            auto frame=AnimationBuffers::acquire(&buffers,n/2);
            t=std::thread([p=std::move(frame)]() mutable {p.reset();});
        }
        for(auto& t:tasks)t.join();
    }
    for(std::size_t i=0;i<n;++i)
        if(a->data()[i]!=101)throw std::logic_error("Retired stream invalidated frame");
}
