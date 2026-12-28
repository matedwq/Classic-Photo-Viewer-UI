#pragma once
// Typed, non-variadic calls are required by the Darwin arm64 ABI, including
// CGRect/CGPoint arguments and return values. No Objective-C++ translation units.
#include <CoreGraphics/CoreGraphics.h>
#include <objc/runtime.h>
#include <objc/message.h>
#include <dispatch/dispatch.h>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>
#include <cstdint>

namespace cpv::mac {
template<class R=void,class... A>
inline R send(id receiver,const char* selector,A... args){
#if defined(CPV_MAC_TEST_HOST) && defined(__x86_64__)
    // The Intel CI host uses hidden structure returns for large structs.
    if constexpr(std::is_same_v<R,CGRect>){
        CGRect out{};
        using Indirect=void(*)(CGRect*,id,SEL,A...);
        reinterpret_cast<Indirect>(objc_msgSend_stret)(&out,receiver,sel_registerName(selector),args...);
        return out;
    }
#endif
    using Method=R(*)(id,SEL,A...);
    return reinterpret_cast<Method>(objc_msgSend)(receiver,sel_registerName(selector),args...);
}
inline id type(const char* name){return reinterpret_cast<id>(objc_getClass(name));}
inline id allocate(const char* name){return send<id>(type(name),"alloc");}
inline id create(const char* name){return send<id>(allocate(name),"init");}
inline id string(const std::string& value){
    auto s=send<id>(type("NSString"),"stringWithUTF8String:",value.c_str());
    return s?s:send<id>(type("NSString"),"stringWithUTF8String:","?");
}
inline std::string utf8(id s){
    auto p=send<const char*>(s,"UTF8String");return p?p:"";
}
template<class F>inline void method(Class c,const char* selector,F f,const char* signature){
    if(!class_addMethod(c,sel_registerName(selector),reinterpret_cast<IMP>(f),signature))
        throw std::runtime_error("Cannot register native callback");
}
struct Pool{
    id object=create("NSAutoreleasePool");
    ~Pool(){send(object,"drain");}
};
template<class F>void post(dispatch_queue_t queue,F f){
    dispatch_async_f(queue,new F(std::move(f)),[](void* p){
        std::unique_ptr<F> task(static_cast<F*>(p));
        Pool pool;
        try{(*task)();}catch(...){/* Never unwind through a system callback. */}
    });
}
template<class F>void main_thread(F f){post(dispatch_get_main_queue(),std::move(f));}
using Picture=std::shared_ptr<std::remove_pointer_t<CGImageRef>>;
inline CGColorSpaceRef display_srgb(){
    static const auto space=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    return space;
}
template<class T,class Data>Picture make_picture(unsigned w,unsigned h,std::unique_ptr<Data> owner,const T* bytes,std::size_t count,bool opaque=false){
    constexpr bool hdr=std::is_same_v<T,float>;
    if(!w||!h||count!=4ull*w*h)throw std::runtime_error("Invalid surface");
    auto provider=CGDataProviderCreateWithData(owner.get(),bytes,count*sizeof(T),
        [](void* info,const void*,size_t){std::unique_ptr<Data> release(static_cast<typename std::unique_ptr<Data>::pointer>(info));});
    if(!provider)throw std::bad_alloc();
    owner.release();
    auto color=hdr?CGColorSpaceCreateWithName(kCGColorSpaceExtendedLinearSRGB):display_srgb();
    if(!color){CGDataProviderRelease(provider);throw std::bad_alloc();}
    const unsigned flags=hdr?(unsigned(kCGBitmapByteOrder32Little)|unsigned(kCGBitmapFloatComponents)|unsigned(kCGImageAlphaLast)):
        (unsigned(kCGBitmapByteOrder32Little)|unsigned(opaque?kCGImageAlphaNoneSkipFirst:kCGImageAlphaPremultipliedFirst));
    auto image=CGImageCreate(w,h,sizeof(T)*8,sizeof(T)*32,w*4ull*sizeof(T),color,
        CGBitmapInfo(flags),provider,nullptr,true,kCGRenderingIntentDefault);
    CGDataProviderRelease(provider);if constexpr(hdr)CGColorSpaceRelease(color);
    if(!image)throw std::runtime_error("Cannot create native surface");
    return Picture(image,CGImageRelease);
}
template<class T>Picture picture(unsigned w,unsigned h,std::vector<T>&& pixels,bool opaque=false){
    auto owner=std::make_unique<std::vector<T>>(std::move(pixels));
    const auto* data=owner->data();
    auto count=owner->size();
    return make_picture(w,h,std::move(owner),data,count,opaque);
}
}
