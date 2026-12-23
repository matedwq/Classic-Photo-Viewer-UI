#include "cocoa.hpp"
#include "media.hpp"
#include <cmath>
extern "C" int NSExtensionMain(int,char**);
namespace cpv::mac {
using Completion=void(^)(id,id);
void provide(id,SEL,id request,Completion complete){
    Pool pool;
    id reply{};
    try{
        auto file=send<id>(request,"fileURL");
        auto max=send<CGSize>(request,"maximumSize");
        auto scale=std::max(1.,send<double>(request,"scale"));
        auto edge=unsigned(std::clamp(std::ceil(std::max(max.width,max.height)*scale),1.,1024.));
        auto t=thumbnail(utf8(send<id>(file,"path")),edge);
        // decode_thumbnail_stream already returns premultiplied BGRA.
        auto image=picture(t.width,t.height,std::move(t.pixels));
        auto bounds=CGRectMake(0,0,t.width/scale,t.height/scale);
        BOOL (^draw)(CGContextRef)=^BOOL(CGContextRef context){
            CGContextDrawImage(context,bounds,image.get());
            return true;
        };
        reply=send<id>(type("QLThumbnailReply"),"replyWithContextSize:drawingBlock:",bounds.size,draw);
    }catch(...){}
    auto error=reply?id{}:send<id>(type("NSError"),"errorWithDomain:code:userInfo:",
        string("io.github.matedwq.cpv.thumbnail"),1L,id{});
    complete(reply,error);
}
}
int main(int argc,char** argv){
    using namespace cpv::mac;
    auto parent=objc_getClass("QLThumbnailProvider");
    if(!parent)return 1;
    auto provider=objc_allocateClassPair(parent,"CPVThumbnailProvider",0);
    if(!provider)return 2;
    method(provider,"provideThumbnailForFileRequest:completionHandler:",provide,"v@:@@?");
    objc_registerClassPair(provider);
    return NSExtensionMain(argc,argv);
}
