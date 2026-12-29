#include "cocoa.hpp"
#include "animation_surface.hpp"
#include "media.hpp"
#include "checksums.hpp"
#include "diagnostic.hpp"
#include "image_properties.hpp"
#include "pixel_ops.hpp"
#include "zoom_model.hpp"
#include "detail.hpp"
#include <CoreFoundation/CoreFoundation.h>
#include "benchmark.hpp"
#include "benchmark_v3.hpp"
#include "version.hpp"
#include <chrono>
#include <atomic>
#include <optional>
#include <deque>
#include <iostream>
#include <cmath>
#include <dlfcn.h>
#include <fcntl.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <unistd.h>

namespace cpv::mac {
namespace z=cpv::zoom_model;
using Clock=std::chrono::steady_clock;
using namespace std::chrono_literals;
enum Action:long {Open=1,Previous,Next,ZoomOut,ZoomIn,Fit,Actual,Left,Right,Full,Pause,PrevPage,NextPage,
    Properties,Checksums,Diagnostic,About,Run,Cancel,Export,Compare,Bench,Quit,Reveal,Copy,DiagnosticAll,ChangeSuite,ChangeMode};
struct Frame{
    Picture image,fitted;
    unsigned width{},height{},overviewEdge{},page{},pages{};
    std::uint64_t delayNS{};
    std::size_t index{};
    bool animated{},refinable{},hdr{};
    std::string title;
};
struct State{
    bool suspended{};
    id app{},window{},view{},delegate{},timer{},status{},context{};
    dispatch_queue_t worker=dispatch_queue_create("cpv.viewer",
        dispatch_queue_attr_make_with_qos_class(DISPATCH_QUEUE_SERIAL,QOS_CLASS_USER_INITIATED,0));
    dispatch_queue_t auxiliary=dispatch_queue_create("cpv.tools",DISPATCH_QUEUE_SERIAL);
    std::shared_ptr<Media> media;
    fs::path path,launchFile;
    std::string windowTitle;
    Frame front;
    // The worker owns the player. Only the UI clock publishes its snapshots.
    std::deque<Frame> ready;
    dispatch_source_t alarm{};
    CFRunLoopSourceRef presentation{};
    id activity{},motionLayer{};
    unsigned turns{};
    double zoom{};
    z::Point pan{};
    std::atomic_uint64_t request{},revision{};
    bool playing=true,busy=false,advancing=false,rendering=false;
    Clock::time_point deadline{},refine{},armed=Clock::time_point::max();
    // Store tile edges in page space. A pending zoom or pan can draw the
    // previous detail at its new location without reusing any older page.
    struct Patch{Picture pixels;double x0,y0,x1,y1;viewport::Tile key;};
    std::vector<Patch> detail;
    std::stop_source refinement,opening;
    id report{},text{},score{},instructions{},threads{},mode{},isa{},format{},tasks{},saveAs{};
    id suite{},runButton{},stopButton{},exportButton{},compareButton{};
    unsigned benchTicket{};
    bool running=false;
    std::stop_source cancel;
    std::optional<bench::Report> result;
};
// AppKit can terminate without draining worker queues. Keep process state alive
// until the operating system tears down the application.
State& ui(){static auto value=new State;return *value;}
void message(const std::string& title,const std::string& body){
    auto alert=create("NSAlert");
    send(alert,"setMessageText:",string(title));
    send(alert,"setInformativeText:",string(body));
    send<long>(alert,"runModal");send(alert,"release");
}
void status(std::string s){send(ui().status,"setStringValue:",string(s));}
void redraw();
void tick(id,SEL,id);
void prepare_next();
void playback_activity(bool active){
    auto& s=ui();
    if(active==bool(s.activity))return;
    auto info=send<id>(type("NSProcessInfo"),"processInfo");
    if(active){
        // NSActivityUserInitiatedAllowingIdleSystemSleep | NSActivityLatencyCritical.
        // Do not disable display or system sleep. Release when the window is hidden.
        constexpr unsigned long options=0x00effffful|0xff00000000ul;
        auto token=send<id>(info,"beginActivityWithOptions:reason:",options,string("Playing animated picture"));
        s.activity=send<id>(token,"retain");
    }else{
        send(info,"endActivity:",s.activity);
        send(s.activity,"release");
        s.activity=nullptr;
    }
}
void schedule(){
    auto& s=ui();
    if(s.timer){send(s.timer,"invalidate");s.timer=nullptr;}
    const bool visible=s.media&&!s.busy&&!s.suspended;
    const bool playing=visible&&s.front.animated&&s.playing;
    playback_activity(playing);
    auto due=Clock::time_point::max();
    if(playing){
        const auto limit=s.front.refinable?0u:lookahead_frames(s.front.width,s.front.height,s.front.delayNS);
        if(!s.advancing&&s.ready.size()<limit&&
           (s.ready.empty()||(s.ready.back().animated&&s.ready.back().delayNS<=500000000)))
            prepare_next();
        if(!s.ready.empty()||!s.advancing)due=s.deadline;
    }
    if(visible&&s.front.refinable&&!s.rendering)due=std::min(due,s.refine);
    if(playing&&due!=Clock::time_point::max()){
        // A strict timer on the main dispatch queue can sit behind unrelated
        // launch work or stop during event tracking. Only signal the run loop
        // from the timer queue. All frame state stays on the AppKit thread.
        if(!s.presentation){
            CFRunLoopSourceContext context{};
            context.perform=[](void*){
                auto& state=ui();
                if(state.armed==Clock::time_point::max())return;
                state.armed=Clock::time_point::max();
                tick(nil,nullptr,nil); // rechecks the current monotonic deadline
            };
            s.presentation=CFRunLoopSourceCreate(nullptr,-1,&context);
            if(s.presentation)
                CFRunLoopAddSource(CFRunLoopGetMain(),s.presentation,kCFRunLoopCommonModes);
        }
        if(!s.alarm&&s.presentation){
            auto queue=dispatch_get_global_queue(QOS_CLASS_USER_INTERACTIVE,0);
            s.alarm=dispatch_source_create(DISPATCH_SOURCE_TYPE_TIMER,0,DISPATCH_TIMER_STRICT,queue);
            if(s.alarm){
                dispatch_set_context(s.alarm,s.presentation);
                dispatch_source_set_event_handler_f(s.alarm,[](void* source){
                    CFRunLoopSourceSignal(static_cast<CFRunLoopSourceRef>(source));
                    CFRunLoopWakeUp(CFRunLoopGetMain());
                });
                dispatch_activate(s.alarm);
            }
        }
        if(s.alarm){
            // Worker completions often arrive in a burst. A ready successor
            // does not change the already armed one-shot for the front image.
            if(s.armed==due)return;
            s.armed=due;
            auto ns=std::chrono::duration_cast<std::chrono::nanoseconds>(due-Clock::now()).count();
            dispatch_source_set_timer(s.alarm,dispatch_time(DISPATCH_TIME_NOW,std::max<std::int64_t>(1,ns)),DISPATCH_TIME_FOREVER,0);
            return;
        }
    }
    s.armed=Clock::time_point::max();
    if(s.alarm)dispatch_source_set_timer(s.alarm,DISPATCH_TIME_FOREVER,DISPATCH_TIME_FOREVER,0);
    if(due==Clock::time_point::max())return;
    double seconds=std::max(.001,std::chrono::duration<double>(due-Clock::now()).count());
    s.timer=send<id>(type("NSTimer"),"scheduledTimerWithTimeInterval:target:selector:userInfo:repeats:",
        seconds,s.delegate,sel_registerName("tick:"),id{},BOOL(false));
}
void invalidate(bool keepPage=false){
    auto& s=ui();
    ++s.revision;s.refinement.request_stop();
    if(!keepPage)s.detail.clear();
    s.refine=Clock::now()+70ms;
    redraw();schedule();
}
double density(){return std::max(1.,send<double>(ui().window,"backingScaleFactor"));}
struct Geometry{
    double scale=density();
    CGRect rect=send<CGRect>(ui().view,"bounds");
    int w=std::max(1,int(rect.size.width*scale)),h=std::max(1,int(rect.size.height*scale));
    unsigned x=ui().turns%2?ui().front.height:ui().front.width;
    unsigned y=ui().turns%2?ui().front.width:ui().front.height;
    double fit=z::fit_bound(std::min(double(w)/std::max(x,1u),double(h)/std::max(y,1u)));
    double zoom=std::max(fit,ui().zoom);
    z::Rect image=z::draw_rect(w,h,x,y,zoom,ui().pan);
};
// Use the same sRGB canvas, white background and high interpolation as
// drawRect. Retain the original surface for zoom, rotation and inspection.
struct FitSize{unsigned w{},h{};};
Picture fit_animation(const Picture& src,FitSize size){
    if(!src||!size.w||!size.h||size.w>=CGImageGetWidth(src.get())||
       size.h>=CGImageGetHeight(src.get())||std::uint64_t(size.w)*size.h>4u*1024*1024)return {};
    auto flags=CGBitmapInfo(unsigned(kCGBitmapByteOrder32Little)|unsigned(kCGImageAlphaPremultipliedFirst));
    auto ctx=CGBitmapContextCreate(nullptr,size.w,size.h,8,0,display_srgb(),flags);
    if(!ctx)return {};
    auto rect=CGRectMake(0,0,size.w,size.h);
    CGContextSetRGBFillColor(ctx,1,1,1,1);
    CGContextFillRect(ctx,rect);
    CGContextSetInterpolationQuality(ctx,kCGInterpolationHigh);
    CGContextDrawImage(ctx,rect,src.get());
    auto image=CGBitmapContextCreateImage(ctx);
    CGContextRelease(ctx);
    return image?Picture(image,CGImageRelease):Picture{};
}
// On macOS 26 redrawing the view's backing store for each frame can
// synchronously wait for the preceding texture. Replace just the animated
// layer, at the exact destination pixel dimensions, with implicit fades off.
bool publish_animation(){
    auto& s=ui();
    if(!s.front.animated||!s.front.image||s.front.hdr||s.turns||!s.detail.empty())return false;
    Geometry g;
    const auto r=g.image;
    const auto width=r.right-r.left,height=r.bottom-r.top;
    if(g.zoom>1.||width<=0||height<=0||r.left<0||r.top<0||r.right>g.w||r.bottom>g.h)return false;
    auto matches=[&](const Picture& p){
        return p&&CGImageGetWidth(p.get())==unsigned(width)&&CGImageGetHeight(p.get())==unsigned(height);
    };
    auto image=s.front.image;
    if(!matches(image)){
        // A resize can invalidate the precomputed size between decode and display.
        if(!matches(s.front.fitted))
            s.front.fitted=fit_animation(image,{unsigned(width),unsigned(height)});
        if(!matches(s.front.fitted))return false;
        image=s.front.fitted;
    }
    auto canvas=send<id>(s.view,"layer");
    if(!canvas)return false;
    const bool entering=!s.motionLayer;
    if(entering){
        s.motionLayer=create("CALayer");
        if(!s.motionLayer)return false;
    }
    auto tx=type("CATransaction");
    send(tx,"begin");
    send(tx,"setDisableActions:",BOOL(true));
    if(send<id>(s.motionLayer,"superlayer")!=canvas)
        send(canvas,"addSublayer:",s.motionLayer);
    send(s.motionLayer,"setContentsScale:",g.scale);
    send(s.motionLayer,"setFrame:",CGRectMake(r.left/g.scale,(g.h-r.bottom)/g.scale,
                                              width/g.scale,height/g.scale));
    send(s.motionLayer,"setContents:",image.get());
    send(tx,"commit");
    // Clear a previous document or photograph just once, behind the layer.
    if(entering)send(s.view,"setNeedsDisplay:",BOOL(true));
    return true;
}
void redraw(){
    auto& s=ui();
    if(__builtin_available(macOS 26.0,*)){
        if(publish_animation())return;
    }
    if(s.motionLayer){
        auto tx=type("CATransaction");
        send(tx,"begin");
        send(tx,"setDisableActions:",BOOL(true));
        send(s.motionLayer,"removeFromSuperlayer");
        send(s.motionLayer,"release");
        s.motionLayer=nil;
        send(tx,"commit");
    }
    send(s.view,"setNeedsDisplay:",BOOL(true));
}
void zoom(double factor,std::optional<z::Point> anchor={}){
    auto& s=ui();
    if(!s.front.image)return;
    Geometry g;
    auto value=factor>0?std::clamp(g.zoom*factor,g.fit,z::maximum):factor==0?g.fit:1.;
    s.pan=z::anchored_pan(g.w,g.h,g.x,g.y,g.zoom,value,s.pan,anchor);
    s.zoom=value<=g.fit?0:value;
    invalidate(true);
}
void draw(id,SEL,CGRect){
    auto& s=ui();
    auto ctx=send<CGContextRef>(send<id>(type("NSGraphicsContext"),"currentContext"),"CGContext");
    if(!ctx)return;
    Geometry g;
    CGContextSetRGBFillColor(ctx,1,1,1,1);
    CGContextFillRect(ctx,g.rect);
    if(!s.front.image||s.motionLayer)return;
    auto r=g.image;
    double w=(r.right-r.left)/g.scale,h=(r.bottom-r.top)/g.scale;
    CGContextSaveGState(ctx);
    CGContextSetInterpolationQuality(ctx,kCGInterpolationHigh);
    CGContextTranslateCTM(ctx,r.left/g.scale+w/2,(g.h-r.bottom)/g.scale+h/2);
    CGContextRotateCTM(ctx,-1.5707963267948966*s.turns);
    if(s.turns%2)std::swap(w,h);
    CGContextDrawImage(ctx,CGRectMake(-w/2,-h/2,w,h),s.front.image.get());
    CGContextRestoreGState(ctx);
    for(const auto& patch:s.detail){
        auto x=[&](double u){return r.left+std::round(u*(r.right-r.left));};
        auto y=[&](double v){return g.h-r.top-std::round(v*(r.bottom-r.top));};
        auto bounds=CGRectMake(x(patch.x0)/g.scale,y(patch.y1)/g.scale,
                               (x(patch.x1)-x(patch.x0))/g.scale,(y(patch.y0)-y(patch.y1))/g.scale);
        if(!CGRectIntersectsRect(bounds,g.rect))continue;
        CGContextSetRGBFillColor(ctx,1,1,1,1);
        CGContextFillRect(ctx,bounds);
        CGContextDrawImage(ctx,bounds,patch.pixels.get());
    }
}
// The source is immutable for cached images. For uncached frames the
// same conversion runs in-place, with a disjoint range per worker.
void premultiply_photo(const Image& im,std::uint8_t* out){
    const auto count=im.pixels.size()/4;
    constexpr std::size_t band=512*1024;
    heif_parallel_for(0,(count+band-1)/band,count>=4*band?3:1,[&](std::size_t i){
        const auto start=i*band;
        pixel_ops::convert(im.pixels.data()+4*start,out+4*start,std::min(band,count-start),pixel_ops::Op::premultiply);
    });
}
Picture raster(Image im,bool opaque=false){
    const bool alpha=!opaque&&has_transparency(im);
    if(alpha)premultiply_photo(im,im.pixels.data());
    return picture(im.width,im.height,std::move(im.pixels),!alpha);
}
Frame prepare(Media& m,bool advancing=false,Picture previous={}){
    const auto* rows=m.animation?m.animation->direct_rows():nullptr;
    const Image dimensions{rows?rows->width():0u,rows?rows->height():0u,{}};
    const auto& im=rows?dimensions:m.frame();
    Frame f;
    f.width=im.width;f.height=im.height;f.page=m.page;f.pages=m.pages;
    f.refinable=bool(m.vector);
    if(m.flat){
        f.width=m.flat->width;f.height=m.flat->height;
        f.refinable=true;
    }
    if(m.photoSource){
        f.width=m.photoSource->width;f.height=m.photoSource->height;
        f.refinable=true;
    }
    if(m.preview&&(m.flat||m.photoSource||!m.directories.empty()))f.overviewEdge=std::max(im.width,im.height);
    if(m.preview&&!m.directories.empty()){
        const auto& level=m.directories.at(m.page).full;
        f.width=level.width;f.height=level.height;
        if(level.orientation>=5)std::swap(f.width,f.height);
        f.refinable=true;
    }
    if(!advancing){
        f.title=m.path.filename().string();
        if(!m.photoType.empty())f.title+=" ["+std::string(m.photoType)+"]";
        if(m.pages>1)f.title+="   "+std::to_string(m.page+1)+" / "+std::to_string(m.pages);
        if(m.partial)f.title+=" [Partial]";
        if(m.preview&&!f.refinable)f.title+=" [Preview]";
        else if(m.savedComposite)f.title+=" [Saved composite]";
    }
    if(m.animation){
        f.animated=!m.animation->finished();
        f.index=m.animation->index();
        f.delayNS=m.animation->presentation_ns();
        f.image=previous&&m.animation->unchanged()?std::move(previous):animation_surface(m.animation);
    }else{
        if(!m.linear.empty()){
            try{f.image=picture(im.width,im.height,std::move(m.linear));f.hdr=true;}
            catch(const std::exception&){m.linear.clear();}
        }
        if(m.sharedStill){
            if(!m.knownOpaque&&has_transparency(im)){
                // The immutable cache holds straight pixels. Write every
                // output byte once and transfer the premultiplied allocation.
                auto pixels=std::make_unique_for_overwrite<std::uint8_t[]>(im.pixels.size());
                const auto* data=pixels.get();
                premultiply_photo(im,pixels.get());
                auto owner=std::make_unique<decltype(pixels)>(std::move(pixels));
                f.image=make_picture(im.width,im.height,std::move(owner),data,im.pixels.size());
            }
            else {
                auto owner=std::make_unique<std::shared_ptr<const Image>>(m.sharedStill);
                f.image=make_picture(im.width,im.height,std::move(owner),im.pixels.data(),im.pixels.size(),true);
            }
        }else if(!f.image)f.image=raster(std::move(m.still),m.knownOpaque);
        m.still={};
    }
    return f;
}
void title(const std::string& file){
    auto& s=ui();
    if(s.windowTitle==file)return;
    s.windowTitle=file;
    send(s.window,"setTitle:",string(file.empty()?"Classic Photo Viewer UI":file+" — Classic Photo Viewer UI"));
}
void did_launch(id,SEL,id){
    // AppKit may finish delivering launch events after this notification.
    // Retire the one-use command-line identity on the next main queue turn.
    main_thread([]{ui().launchFile.clear();});
}
void show(Frame next,bool reset){
    auto& s=ui();
    const bool geometryChanged=next.width!=s.front.width||next.height!=s.front.height||next.hdr!=s.front.hdr;
    const bool held=!reset&&!geometryChanged&&next.image==s.front.image;
    if(!reset)next.title=std::move(s.front.title);
    s.front=std::move(next);
    if(reset){s.ready.clear();s.advancing=false;s.zoom=0;s.pan={};s.turns=0;s.playing=true;}
    auto now=Clock::now();
    auto duration=std::chrono::nanoseconds(s.front.delayNS);
    s.deadline=reset?now+duration:frame_deadline(s.deadline,now,duration);
    if(reset)title(s.front.title);
    if(reset||geometryChanged)status(std::to_string(s.front.width)+" × "+std::to_string(s.front.height)+(s.front.hdr?"    HDR":""));
    if(held)schedule();else invalidate();
}
// Advisory read only. Avoid external volumes, placeholders and symlinks.
void hint_next(const fs::path& p,std::stop_token stop){
    struct stat st{};
    struct statfs volume{};
    if(stop.stop_requested()||lstat(p.c_str(),&st)||!S_ISREG(st.st_mode)||st.st_size<=0||
#ifdef SF_DATALESS
       (st.st_flags&SF_DATALESS)||
#else
       !st.st_blocks||
#endif
       statfs(p.c_str(),&volume)||!(volume.f_flags&MNT_LOCAL))return;
    int fd=open(p.c_str(),O_RDONLY|O_NOFOLLOW|O_CLOEXEC|O_NONBLOCK);
    if(fd<0)return;
    if(!stop.stop_requested()){
        struct radvisory hint{0,int(std::min<off_t>(st.st_size,2<<20))};
        fcntl(fd,F_RDADVISE,&hint);
    }
    close(fd);
}
float headroom(id screen){
    // Use current display headroom when available. A newly attached layer
    // can report unity until its first extended range frame is submitted.
    const double potential=screen?send<double>(screen,"maximumPotentialExtendedDynamicRangeColorComponentValue"):1.;
    const double currentRange=potential>1?send<double>(screen,"maximumExtendedDynamicRangeColorComponentValue"):1.;
    return potential>1?float(currentRange>1?currentRange:potential):0.f;
}
void open_file(fs::path path,int step=0,int pageStep=0){
    if(path.empty())return;
    auto& s=ui();
    if(pageStep&&(!s.media||s.busy||s.front.pages<=1))return;
    const auto ticket=++s.request;
    const auto page=std::clamp(int(s.front.page)+pageStep,0,int(std::max(s.front.pages,1u))-1);
    const bool launching=!s.window;
    const auto firstName=!s.media&&!step&&!pageStep?path.filename().string():std::string{};
    const float edr=headroom(launching?send<id>(type("NSScreen"),"mainScreen"):send<id>(s.window,"screen"));
    s.busy=true;if(s.activity)schedule();++s.revision;s.refinement.request_stop();
    s.opening.request_stop();s.opening=std::stop_source{};
    post(s.worker,[path=std::move(path),step,pageStep,page,edr,launching,ticket,old=s.media,stop=s.opening.get_token()]()mutable{
        try{
            fs::path following;
            if(step)path=adjacent(path,step,&following,stop);
            if(ui().request!=ticket)return;
            auto m=pageStep?old:std::make_shared<Media>(path,edr,stop);
            if(pageStep)m->select(page,stop);
            if(stop.stop_requested()||ticket!=ui().request)return;
            auto next=prepare(*m);
            if(stop.stop_requested()||ticket!=ui().request)return;
            main_thread([ticket,path,edr,launching,m=std::move(m),next=std::move(next)]()mutable{
                auto& s=ui();if(ticket!=s.request)return;
                // A restored window can be on a different HDR display.
                if(launching&&edr!=headroom(send<id>(s.window,"screen"))){
                    open_file(std::move(path));
                    return;
                }
                s.busy=false;s.path=path;s.media=std::move(m);
                show(std::move(next),true);
            });
            if(!following.empty()&&!stop.stop_requested()){
                // Coalesce key repeats before touching another file.
                dispatch_after(dispatch_time(DISPATCH_TIME_NOW,30*NSEC_PER_MSEC),
                    dispatch_get_global_queue(QOS_CLASS_UTILITY,0),^{
                        if(!stop.stop_requested())hint_next(following,stop);
                    });
            }
        }catch(const std::exception& e){
            main_thread([ticket,path,why=std::string(e.what())]{
                if(ticket!=ui().request)return;
                ui().busy=false;if(!ui().media)title({});
                schedule();status("Could not open "+path.filename().string());
                message("Could not open "+path.filename().string(),why);
            });
        }
    });
    // Prepare the title while the worker decodes. Keep the current file
    // named during navigation, and update any page/preview suffix on success.
    if(s.window&&!firstName.empty())title(firstName);
    if(s.status)status("Opening…");
}
void refine(){
    auto& s=ui();
    s.refine=Clock::time_point::max();
    if(!s.media||!s.front.refinable)return;
    Geometry g;
    auto tiles=regions(g.image,g.w,g.h,s.turns,bool(s.media->vector));
    if(tiles.empty()||(s.front.overviewEdge&&
       unsigned(std::max(g.image.right-g.image.left,g.image.bottom-g.image.top))<=s.front.overviewEdge)){
        if(!s.detail.empty()){s.detail.clear();redraw();}
        return;
    }
    s.rendering=true;
    s.refinement=std::stop_source{};
    // reset/show invalidates detail on every new file and page. Preserve
    // only exact matches from this page at the current scale and rotation.
    auto previous=s.media->vector?s.detail:std::vector<State::Patch>{};
    post(s.worker,[m=s.media,rev=s.revision.load(),g,tiles=std::move(tiles),
                   previous=std::move(previous),stop=s.refinement.get_token()]{
        std::vector<State::Patch> detail;
        try{
            detail.reserve(tiles.size());
            for(auto& t:tiles){
                if(stop.stop_requested())break;
                if(auto it=std::find_if(previous.begin(),previous.end(),[&](auto& p){return p.key==t;});
                   it!=previous.end()){
                    detail.push_back(*it);
                    continue;
                }
                auto im=detail_region(*m,t,stop);
                if(stop.stop_requested())break;
                double width=g.image.right-g.image.left,height=g.image.bottom-g.image.top;
                detail.push_back({raster(std::move(im)),t.x/width,t.y/height,
                                  (t.x+t.w)/width,(t.y+t.h)/height,t});
            }
        }catch(...){detail.clear();}
        main_thread([detail=std::move(detail),rev]()mutable{
            auto& s=ui();s.rendering=false;schedule();
            if(rev==s.revision&&!detail.empty()){s.detail=std::move(detail);redraw();}
        });
    });
}
// Keep the previous picture visible through a missed deadline. The first
// completion after the deadline presents immediately. A pause or a failed
// open retains the prepared successor without stepping over a frame.
void present_ready(){
    auto& s=ui();
    if(!s.ready.empty()&&s.playing&&!s.suspended&&!s.busy&&Clock::now()>=s.deadline){
        auto next=std::move(s.ready.front());
        s.ready.pop_front();
        if(next.image)show(std::move(next),false);
        else {s.playing=false;s.front.animated=false;schedule();}
    }else schedule();
}
void prepare_next(){
    auto& s=ui();
    s.advancing=true;
    auto previous=s.ready.empty()?s.front.image:s.ready.back().image;
    FitSize fit;
    if(__builtin_available(macOS 26.0,*)){
        if(!s.turns&&!s.front.hdr&&s.front.animated){
            Geometry g;
            if(g.zoom<1.){
                const auto r=g.image;
                fit={unsigned(r.right-r.left),unsigned(r.bottom-r.top)};
            }
        }
    }
    post(s.worker,[m=s.media,ticket=s.request.load(),previous=std::move(previous),fit]()mutable{
        Frame next;
        const bool start=ticket==ui().request;
        try{
            if(start&&m->animation->advance()){
                next=prepare(*m,true,std::move(previous));
                // Honour the existing 32 MiB lookahead allowance, including
                // the full input and any additional fitted frame in flight.
                const auto count=lookahead_frames(next.width,next.height,next.delayNS);
                const auto pixels=std::uint64_t(next.width)*next.height+std::uint64_t(fit.w)*fit.h;
                if(fit.w&&count&&pixels<=8u*1024*1024/count)
                    next.fitted=fit_animation(next.image,fit);
            }
        }catch(...){}
        main_thread([m,start,next=std::move(next)]()mutable{
            auto& s=ui();
            if(m!=s.media)return;
            s.advancing=false;
            if(start)s.ready.emplace_back(std::move(next));
            present_ready();
        });
    });
}
void tick(id,SEL,id){
    auto& s=ui();
    if(s.timer){send(s.timer,"invalidate");s.timer=nullptr;}
    if(s.busy||!s.media||s.suspended)return;
    if(!s.rendering&&Clock::now()>=s.refine)refine();
    if(!s.front.animated||!s.playing||Clock::now()<s.deadline){schedule();return;}
    if(!s.ready.empty())present_ready();
    else if(!s.advancing)prepare_next();
}
id window(const std::string& title,double w,double h){
    auto win=send<id>(allocate("NSWindow"),"initWithContentRect:styleMask:backing:defer:",
        CGRectMake(0,0,w,h),15ul,2ul,BOOL(false));
    send(win,"setTitle:",string(title));send(win,"setReleasedWhenClosed:",BOOL(false));send(win,"center");
    return win;
}
id button(id parent,const std::string& label,long action,CGRect frame,unsigned long mask=0){
    auto b=send<id>(type("NSButton"),"buttonWithTitle:target:action:",string(label),ui().delegate,sel_registerName("perform:"));
    send(b,"setTag:",action);send(b,"setFrame:",frame);send(b,"setAutoresizingMask:",mask);
    send(parent,"addSubview:",b);
    return b;
}
id label(id parent,CGRect frame){
    auto l=send<id>(type("NSTextField"),"labelWithString:",string(""));
    send(l,"setFrame:",frame);send(parent,"addSubview:",l);
    return l;
}
id text_box(id parent,CGRect frame){
    auto scroll=send<id>(allocate("NSScrollView"),"initWithFrame:",frame);
    send(scroll,"setHasVerticalScroller:",BOOL(true));send(scroll,"setAutoresizingMask:",18ul);
    auto size=send<CGSize>(scroll,"contentSize");
    auto view=send<id>(allocate("NSTextView"),"initWithFrame:",CGRectMake(0,0,size.width,size.height));
    send(view,"setEditable:",BOOL(false));send(view,"setSelectable:",BOOL(true));
    send(view,"setVerticallyResizable:",BOOL(true));send(view,"setAutoresizingMask:",2ul);
    send(view,"setFont:",send<id>(type("NSFont"),"monospacedSystemFontOfSize:weight:",12.,0.));
    send(scroll,"setDocumentView:",view);send(parent,"addSubview:",scroll);
    send(scroll,"release");send(view,"release");return view;
}
void inspect(long action){
    auto& s=ui();
    if(!s.media)return;
    status("Reading…");
    post(s.auxiliary,[path=s.path,w=s.front.width,h=s.front.height,action]{
        std::string text,title;
        try{
            if(action==Properties){
                title="Properties";
                auto bytes=read_file(path);
                PropertyFile file{path.filename().string(),path.string(),path.extension().string(),{},{},bytes.size()};
                text=inspect_image_properties(bytes,file,w,h).copy_all();
            }else if(action==Checksums){
                title="Checksums";
                std::ifstream f(path,std::ios::binary);
                std::array<std::uint8_t,65536> chunk{};
                ChecksumStream sum;
                while(f.read(reinterpret_cast<char*>(chunk.data()),chunk.size())||f.gcount())
                    sum.update(std::span(chunk).first(f.gcount()));
                if(!f.eof())throw std::runtime_error("Could not read file");
                auto d=sum.digest();
                text="CRC32    "+d.crc32+"\nMD5      "+d.md5+"\nSHA-1    "+d.sha1+"\nSHA-256  "+d.sha256+"\nSHA-512  "+d.sha512;
            }else{
                title="Classic Photo Diagnostic 2";
                diagnostic::Progress p;
                text=diagnostic::scan({path},p,action==DiagnosticAll?diagnostic::Scope::all:diagnostic::Scope::first).text;
            }
        }catch(const std::exception& e){text=e.what();}
        main_thread([title,text]{
            auto win=window(title,640,520);
            auto view=text_box(send<id>(win,"contentView"),CGRectMake(12,12,616,496));
            send(view,"setString:",string(text));send(win,"setReleasedWhenClosed:",BOOL(true));
            send(win,"makeKeyAndOrderFront:",id{});status("");
        });
    });
}

id popup(id parent,double x,double y,double w,std::initializer_list<const char*> items){
    auto p=send<id>(allocate("NSPopUpButton"),"initWithFrame:pullsDown:",CGRectMake(x,y,w,27),BOOL(false));
    for(auto item:items)send(p,"addItemWithTitle:",string(item));
    send(parent,"addSubview:",p);send(p,"release");return p;
}
bench::Simd bench_isa(){
    auto i=send<long>(ui().isa,"indexOfSelectedItem");
    return i==2?bench::Simd::neon:bench::Simd(i);
}
void bench_controls(){
    auto& s=ui();
    send(s.instructions,"setStringValue:",string("Instructions    "+bench::selected_instructions(bench_isa())));
    bool idle=!s.running,custom=send<long>(s.mode,"indexOfSelectedItem")==long(bench::Mode::custom);
    for(id item:{s.mode,s.threads,s.isa,s.suite,s.runButton})send(item,"setEnabled:",BOOL(idle));
    send(s.stopButton,"setEnabled:",BOOL(!idle));
    send(s.exportButton,"setEnabled:",BOOL(idle&&s.result.has_value()));
    send(s.compareButton,"setEnabled:",BOOL(idle&&s.result&&s.result->complete&&s.result->config.mode!=bench::Mode::stress));
    send(s.format,"setEnabled:",BOOL(idle&&custom));
    send(s.tasks,"setEnabled:",BOOL(idle&&custom&&!send<long>(s.suite,"indexOfSelectedItem")));
}
void choose_suite(){
    auto& s=ui();
    if(s.running)return;
    s.result.reset();
    bool v3mode=send<long>(s.suite,"indexOfSelectedItem")!=0;
    const std::string name=bench::suites[v3mode];
    send(s.report,"setTitle:",string("Benchmark · "+name));
    send(s.format,"removeAllItems");
    send(s.format,"addItemWithTitle:",string(v3mode?"All workloads":"All formats"));
    for(auto entry:(v3mode?bench::v3::names:bench::formats))send(s.format,"addItemWithTitle:",string(entry));
    send(s.format,"selectItemAtIndex:",0L);send(s.tasks,"selectItemAtIndex:",0L);
    send(s.score,"setStringValue:",string(name+"  ·  Generated locally in memory"));
    send(s.text,"setString:",string(v3mode?
        "Custom selects a workload. First open and folder steps use in-memory images.\nLower latency is better. Throughput and Overall increase with speed.":
        "Select Custom to restrict formats or tasks.\nAuto uses the same decoder policy as the viewer."));
    bench_controls();
}
void close_bench(id,SEL,id note){
    auto& s=ui();
    if(send<id>(note,"object")!=s.report)return;
    ++s.benchTicket;
    s.cancel.request_stop();s.running=false;
    send(s.suite,"selectItemAtIndex:",0L);
    choose_suite();
}
void benchmark(){
    auto& s=ui();
    if(!s.report){
        s.report=window("Benchmark · CPV-2",850,590);
        send(s.report,"setContentMinSize:",CGSizeMake(850,590));
        auto view=send<id>(s.report,"contentView");
        auto title=label(view,CGRectMake(16,552,133,22));
        send(title,"setStringValue:",string("Benchmark suite"));
        s.instructions=label(view,CGRectMake(305,552,515,22));
        s.suite=popup(view,150,551,130,{"CPV-2","CPV-3"});
        send(s.suite,"setTag:",long(ChangeSuite));send(s.suite,"setTarget:",s.delegate);
        send(s.suite,"setAction:",sel_registerName("perform:"));
        send(send<id>(type("NSNotificationCenter"),"defaultCenter"),
             "addObserver:selector:name:object:",s.delegate,sel_registerName("closeBench:"),
             string("NSWindowWillCloseNotification"),s.report);
        s.text=text_box(view,CGRectMake(14,121,822,416));
        s.score=label(view,CGRectMake(18,88,812,26));
        send(s.score,"setFont:",send<id>(type("NSFont"),"boldSystemFontOfSize:",16.));
        send(s.score,"setStringValue:",string("CPV-2  ·  Generated locally in memory"));
        s.mode=popup(view,14,53,140,{"Standard","Extended","Stress · 10 min","Custom"});
        s.threads=popup(view,160,53,192,{"Auto (Viewer)","Single Thread","Multi Thread (Batch)"});
        s.isa=popup(view,358,53,106,{"Auto","Scalar","NEON"});
        s.format=popup(view,470,53,172,{"All formats"});
        for(id item:{s.mode,s.isa}){
            send(item,"setTag:",long(ChangeMode));send(item,"setTarget:",s.delegate);
            send(item,"setAction:",sel_registerName("perform:"));
        }
        s.tasks=popup(view,648,53,188,{"All tasks","Photos","Thumbnails","Animation"});
        s.runButton=button(view,"Run",Run,CGRectMake(12,11,100,32));
        s.stopButton=button(view,"Stop",Cancel,CGRectMake(113,11,100,32));
        s.compareButton=button(view,"Compare…",Compare,CGRectMake(220,11,130,32));
        s.saveAs=popup(view,585,13,104,{"TXT","CSV","JSON"});
        s.exportButton=button(view,"Export…",Export,CGRectMake(694,11,144,32));
        for(id item:{title,s.suite,s.instructions})send(item,"setAutoresizingMask:",12ul);
        choose_suite();
    }
    send(s.report,"makeKeyAndOrderFront:",id{});
}
fs::path choose(bool save=false,const std::string& name={}){
    auto panel=save?send<id>(type("NSSavePanel"),"savePanel"):send<id>(type("NSOpenPanel"),"openPanel");
    if(save)send(panel,"setNameFieldStringValue:",string(name));
    if(send<long>(panel,"runModal")!=1)return {};
    return utf8(send<id>(send<id>(panel,"URL"),"path"));
}
void run_bench(){
    auto& s=ui();
    if(s.running)return;
    auto selection=[](id p){return unsigned(send<long>(p,"indexOfSelectedItem"));};
    bench::Config cfg;
    cfg.suite=bench::Suite(selection(s.suite));
    cfg.execution=bench::Threads(selection(s.threads));
    cfg.mode=bench::Mode(selection(s.mode));
    cfg.isa=bench_isa();
    if(cfg.mode==bench::Mode::custom){
        if(auto f=selection(s.format))cfg.selected=1u<<(f-1);
        if(auto task=selection(s.tasks);task&&cfg.suite==bench::Suite::cpv2)cfg.tasks=1u<<(task-1);
    }
    s.running=true;s.cancel=std::stop_source{};s.result.reset();
    send(s.text,"setString:",string("Preparing test inputs…"));
    const unsigned ticket=++s.benchTicket;
    bench_controls();
    send(s.score,"setStringValue:",string(bench::suites[unsigned(cfg.suite)]));
    post(s.auxiliary,[cfg,ticket,stop=s.cancel.get_token()]{
        try{
            auto result=bench::run(cfg,stop,[ticket](const bench::Progress& p){
                std::string lines;
                for(const auto& r:p.rows)lines+=bench::label(r)+"    "+bench::performance(r)+"\n";
                main_thread([ticket,msg=p.activity+"    "+std::to_string(p.done)+" / "+std::to_string(p.total),lines]{
                    if(ticket!=ui().benchTicket||!ui().running)return;
                    send(ui().score,"setStringValue:",string(msg));
                    if(!lines.empty())send(ui().text,"setString:",string(lines));
                });
            });
            main_thread([ticket,result=std::move(result)]()mutable{
                auto& s=ui();
                if(ticket!=s.benchTicket)return;
                s.running=false;
                if(s.cancel.stop_requested()){
                    send(s.score,"setStringValue:",string("Stopped"));
                    send(s.text,"setString:",string("No score recorded."));
                    bench_controls();return;
                }
                s.result=std::move(result);
                auto& r=*s.result;
                send(s.text,"setString:",string(bench::serialize(r,bench::Output::text)));
                const std::string name=bench::suites[unsigned(r.config.suite)];
                send(s.score,"setStringValue:",string(name+"   ·   "+(r.scores.overall>0?
                    "Overall    "+std::to_string(std::lround(r.scores.overall))+" points":"Completed")));
                bench_controls();
            });
        }catch(...){
            std::string reason="Stopped";
            try{throw;}catch(const std::exception& e){reason=e.what();}catch(...){}
            main_thread([ticket,reason]{
                if(ticket!=ui().benchTicket)return;
                ui().running=false;
                send(ui().score,"setStringValue:",string(reason));
                send(ui().text,"setString:",string("No score recorded."));
                bench_controls();
            });
        }
    });
}
void perform(id,SEL,id sender)try{
    auto& s=ui();
    const auto action=send<long>(sender,"tag");
    switch(action){
    case Open:open_file(choose());break;
    case Next:case Previous:open_file(s.path,action==Next?1:-1);break;
    case NextPage:case PrevPage:open_file(s.path,0,action==NextPage?1:-1);break;
    case ZoomIn:zoom(1.25);break;
    case ZoomOut:zoom(.8);break;
    case Fit:zoom(0);break;
    case Actual:zoom(-1);break;
    case Left:case Right:s.detail.clear();s.turns=(s.turns+(action==Left?3:1))%4;zoom(0);break;
    case Full:send(s.window,"toggleFullScreen:",id{});break;
    case Pause:s.playing=!s.playing;s.deadline=Clock::now();schedule();break;
    case Properties:case Checksums:case Diagnostic:case DiagnosticAll:inspect(action);break;
    case About:{
        std::string version;
        for(auto c:version_text)if(c)version+=char(c);
        message("Classic Photo Viewer UI",version+" · macOS Apple silicon (arm64)\nCPV-2 / CPV-3 · Native C++23");break;
    }
    case Bench:benchmark();break;
    case ChangeSuite:choose_suite();break;
    case ChangeMode:bench_controls();break;
    case Run:run_bench();break;
    case Cancel:s.cancel.request_stop();break;
    case Export:if(s.result){
        unsigned n=unsigned(send<long>(s.saveAs,"indexOfSelectedItem"));
        auto path=choose(true,std::string(bench::suites[unsigned(s.result->config.suite)])+(n==2?".json":n?".csv":".txt"));
        if(!path.empty()){
            std::ofstream f(path,std::ios::binary);
            if(!(f<<bench::serialize(*s.result,bench::Output(n)))||!f.flush())
                throw std::runtime_error("Could not write report");
        }
    }break;
    case Compare:if(s.result){
        auto path=choose();
        if(path.empty())break;
        if(fs::file_size(path)>1024*1024)throw std::runtime_error("Report too large");
        auto data=read_file(path);
        auto ref=bench::read_comparison(std::string(data.begin(),data.end()),*s.result);
        message("Overall",std::to_string(std::lround(ref.scores.overall))+" → "+
            std::to_string(std::lround(s.result->scores.overall)));
    }break;
    case Reveal:if(!s.path.empty())send<BOOL>(send<id>(type("NSWorkspace"),"sharedWorkspace"),
        "selectFile:inFileViewerRootedAtPath:",string(s.path.string()),string(""));break;
    case Copy:if(!s.path.empty()){
        auto paste=send<id>(type("NSPasteboard"),"generalPasteboard");
        send<long>(paste,"clearContents");
        auto url=send<id>(type("NSURL"),"fileURLWithPath:",string(s.path.string()));
        send<BOOL>(paste,"writeObjects:",send<id>(type("NSArray"),"arrayWithObject:",url));
    }break;
    case Quit:send(s.app,"terminate:",id{});break;
    }
}catch(const std::exception& e){message("Classic Photo Viewer UI",e.what());}
void key(id,SEL,id event){
    auto& s=ui();
    switch(send<unsigned short>(event,"keyCode")){
    case 123:case 124:open_file(s.path,send<unsigned short>(event,"keyCode")==123?-1:1);break;
    case 116:case 121:open_file(s.path,0,send<unsigned short>(event,"keyCode")==116?-1:1);break;
    case 49:s.playing=!s.playing;s.deadline=Clock::now();schedule();break;
    case 101:benchmark();break;
    case 24:zoom(1.25);break;
    case 27:zoom(.8);break;
    case 53:if(send<unsigned long>(s.window,"styleMask")&(1ul<<14))send(s.window,"toggleFullScreen:",id{});
        else zoom(0);break;
    }
}
void gesture(id view,SEL selector,id event){
    Geometry g;
    auto point=send<CGPoint>(view,"convertPoint:fromView:",send<CGPoint>(event,"locationInWindow"),id{});
    z::Point anchor{point.x*g.scale,g.h-point.y*g.scale};
    if(selector==sel_registerName("magnifyWithEvent:"))zoom(std::max(.1,1.+send<double>(event,"magnification")),anchor);
    else if(selector==sel_registerName("mouseDown:")){
        if(send<long>(event,"clickCount")==2)zoom(ui().zoom?0:-1);
        else send<BOOL>(ui().window,"makeFirstResponder:",view);
    }else if(selector==sel_registerName("scrollWheel:")&&!send<BOOL>(event,"hasPreciseScrollingDeltas"))
        zoom(std::pow(1.15,send<double>(event,"scrollingDeltaY")),anchor);
    else{
        auto& pan=ui().pan;
        const bool drag=selector==sel_registerName("mouseDragged:");
        pan.x+=send<double>(event,drag?"deltaX":"scrollingDeltaX")*g.scale;
        pan.y+=send<double>(event,drag?"deltaY":"scrollingDeltaY")*g.scale*(drag?1:-1);
        pan=z::clamp_pan(g.w,g.h,g.x,g.y,g.zoom,pan);invalidate(true);
    }
}
void add(id menu,const char* title,long tag,const char* shortcut=""){
    auto item=send<id>(menu,"addItemWithTitle:action:keyEquivalent:",string(title),sel_registerName("perform:"),string(shortcut));
    send(item,"setTag:",tag);send(item,"setTarget:",ui().delegate);
}
id menu(id bar,const char* title){
    auto parent=send<id>(bar,"addItemWithTitle:action:keyEquivalent:",string(title),SEL{},string(""));
    auto child=send<id>(allocate("NSMenu"),"initWithTitle:",string(title));
    send(parent,"setSubmenu:",child);send(child,"release");return child;
}
void menus(){
    auto& s=ui();
    auto bar=create("NSMenu");
    auto app=menu(bar,"Classic Photo Viewer UI");
    add(app,"About Classic Photo Viewer UI",About);add(app,"Quit",Quit,"q");
    auto file=menu(bar,"File");
    add(file,"Open…",Open,"o");add(file,"Show in Finder",Reveal);add(file,"Copy File",Copy,"c");
    add(file,"Properties",Properties,"i");add(file,"Checksums",Checksums);add(file,"Diagnostic",Diagnostic);
    add(file,"Diagnostic — All Frames and Pages",DiagnosticAll);
    auto view=menu(bar,"View");
    add(view,"Previous File",Previous);add(view,"Next File",Next);
    add(view,"Zoom In",ZoomIn,"+");add(view,"Zoom Out",ZoomOut,"-");add(view,"Actual Size",Actual,"1");add(view,"Fit",Fit,"0");
    add(view,"Rotate Left",Left,"l");add(view,"Rotate Right",Right,"r");add(view,"Full Screen",Full,"f");add(view,"Play / Pause",Pause);
    add(menu(bar,"Benchmark"),"Benchmark…",Bench,"b");add(menu(bar,"About"),"About…",About);
    s.context=create("NSMenu");add(s.context,"Properties",Properties);add(s.context,"Checksums",Checksums);
    add(s.context,"Show in Finder",Reveal);add(s.context,"Copy File",Copy);add(s.context,"Diagnostic",Diagnostic);
    send(s.view,"setMenu:",s.context);send(s.app,"setMainMenu:",bar);
}


BOOL receive_file(id,SEL,id,id path){
    // AppKit can deliver argv[1] again during finishLaunching. Replacing
    // that same in-flight request queues a second decode behind the first.
    // Only suppress this launch echo. A later open must re-read the file.
    auto& s=ui();
    fs::path file(utf8(path));
    if(!s.launchFile.empty()){
        // Open-document events can use a relative or resolved file URL
        // even when the command line contained an absolute symlink.
        std::error_code error;
        const bool duplicate=s.request.load()==1&&(s.busy||s.front.image)&&
            (file==s.launchFile||fs::equivalent(file,s.launchFile,error));
        s.launchFile.clear();
        if(duplicate)return true;
    }
    open_file(std::move(file));return true;
}
void visibility(id,SEL,id){
    auto& s=ui();
    const bool hidden=send<BOOL>(s.window,"isMiniaturized")||
                      !(send<unsigned long>(s.window,"occlusionState")&2ul);
    if(hidden==s.suspended)return;
    s.suspended=hidden;
    if(!hidden)s.deadline=Clock::now()+std::chrono::nanoseconds(s.front.delayNS);
    schedule();
}
void resize(id,SEL,id){
    auto& s=ui();
    if(s.status){
        auto bounds=send<CGRect>(s.view,"bounds");
        send(s.status,"setFrameSize:",CGSizeMake(std::max(0.,(bounds.size.width-536.)*.5),20));
    }
    invalidate(true);
}
BOOL yes(id,SEL){return true;}
BOOL close_last(id,SEL,id){return true;}
unsigned long dragging(id,SEL,id){return 1;}
BOOL drop(id,SEL,id sender){
    auto p=send<id>(sender,"draggingPasteboard");
    auto url=send<id>(type("NSURL"),"URLFromPasteboard:",p);
    if(!url||!send<BOOL>(url,"isFileURL"))return false;
    open_file(utf8(send<id>(url,"path")));return true;
}
void build(fs::path initial={}){
    // Let the local filesystem bring in the first pages while AppKit
    // loads. The worker still opens and validates the current file.
    if(!initial.empty())
        post(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0),[initial]{hint_next(initial,{});});
    auto& s=ui();
    s.app=send<id>(type("NSApplication"),"sharedApplication");
    // Start decoding while AppKit creates the window, controls and menus.
    if(!initial.empty()){
        s.launchFile=initial;
        open_file(std::move(initial));
    }
    else post(s.auxiliary,[]{
        // Pay the one-off colour space and CPU capability setup while
        // AppKit lays out its controls. No file I/O or benchmark work.
        (void)display_srgb();
        (void)arm_decode_capacity();
    });
    send<BOOL>(s.app,"setActivationPolicy:",0L);
    auto cls=objc_allocateClassPair(objc_getClass("NSObject"),"CPVApplicationDelegate",0);
    method(cls,"applicationDidFinishLaunching:",did_launch,"v@:@");
    method(cls,"application:openFile:",receive_file,"B@:@@");
    method(cls,"applicationShouldTerminateAfterLastWindowClosed:",close_last,"B@:@");
    method(cls,"perform:",perform,"v@:@");
    method(cls,"closeBench:",close_bench,"v@:@");
    method(cls,"tick:",tick,"v@:@");
    method(cls,"windowDidChangeOcclusionState:",visibility,"v@:@");
    method(cls,"windowDidResize:",resize,"v@:@");
    method(cls,"windowDidChangeBackingProperties:",resize,"v@:@");
    objc_registerClassPair(cls);
    s.delegate=create("CPVApplicationDelegate");
    send(s.app,"setDelegate:",s.delegate);
    auto canvas=objc_allocateClassPair(objc_getClass("NSView"),"CPVPhotoSurface",0);
    method(canvas,"drawRect:",draw,"v@:{CGRect={CGPoint=dd}{CGSize=dd}}");
    method(canvas,"acceptsFirstResponder",yes,"B@:");
    method(canvas,"isOpaque",yes,"B@:");
    method(canvas,"keyDown:",key,"v@:@");
    method(canvas,"draggingEntered:",dragging,"Q@:@");
    method(canvas,"performDragOperation:",drop,"B@:@");
    for(auto sel:{"scrollWheel:","magnifyWithEvent:","mouseDown:","mouseDragged:"})method(canvas,sel,gesture,"v@:@");
    objc_registerClassPair(canvas);
    s.window=window("Classic Photo Viewer UI",1000,710);
    // The viewer owns no persistent document window or saved frame queue.
    send(s.window,"setRestorable:",BOOL(false));
    send(s.window,"setDelegate:",s.delegate);
    send(s.window,"setContentMinSize:",CGSizeMake(680,320));
    auto root=send<id>(s.window,"contentView");
    s.view=send<id>(allocate("CPVPhotoSurface"),"initWithFrame:",CGRectMake(0,48,1000,662));
    send(s.view,"setAutoresizingMask:",18ul);
    send(s.view,"setWantsLayer:",BOOL(true));
    auto layer=send<id>(s.view,"layer");
    if(auto range=static_cast<id*>(dlsym(RTLD_DEFAULT,"kCADynamicRangeHigh"));range&&
        send<BOOL>(layer,"respondsToSelector:",sel_registerName("setPreferredDynamicRange:")))
        send(layer,"setPreferredDynamicRange:",*range);
    auto types=send<id>(type("NSArray"),"arrayWithObject:",string("public.file-url"));
    send(s.view,"registerForDraggedTypes:",types);
    send(root,"addSubview:",s.view);
    s.status=label(root,CGRectMake(94,14,238,20));
    send(s.status,"setAutoresizingMask:",0ul);
    if(!s.front.image)status(s.busy?"Opening…":"Open or drop a photo");
    button(root,"Open…",Open,CGRectMake(8,8,82,31));
    for(auto [x,title,action]:std::initializer_list<std::tuple<int,const char*,long>>{
        {336,"−",ZoomOut},{385,"Fit",Fit},{434,"+",ZoomIn},{490,"◀",Previous},{539,"▶",Next},
        {595,"↶",Left},{644,"↷",Right}})
        button(root,title,action,CGRectMake(x,8,49,31),5ul);
    button(root,"Details",Properties,CGRectMake(905,8,85,31),1ul);
    menus();
    send<BOOL>(s.window,"makeFirstResponder:",s.view);
    if(!s.launchFile.empty()&&!s.front.image)title(s.launchFile.filename().string());
    send(s.window,"makeKeyAndOrderFront:",id{});
    send(s.app,"activateIgnoringOtherApps:",BOOL(true));
}
}
int main(int argc,char** argv)try{
    using namespace cpv::mac;
    Pool pool;
    build(argc>1&&argv[1][0]!='-' ? fs::absolute(argv[1]) : fs::path{});
    if(argc>1&&std::string_view(argv[1])=="--self-test"){
        auto& s=ui();
        send(s.app,"finishLaunching");
        if(argc!=3)return 2;
        auto m=std::make_shared<Media>(argv[2]);
        auto f=prepare(*m);
        s.media=m;s.path=m->path;
        show(std::move(f),true);
        auto t=thumbnail(m->path,256);
        zoom(s.front.overviewEdge?-1.:1.5);send(s.view,"display");
        if(s.front.refinable){
            for(unsigned turns:{0u,1u,2u,3u}){
                s.turns=turns;invalidate();
                auto end=Clock::now()+10s;
                while(s.detail.empty()&&Clock::now()<end)
                    CFRunLoopRunInMode(kCFRunLoopDefaultMode,.01,true);
                if(s.detail.empty())return 4;
                Geometry g;
                auto tiles=regions(g.image,g.w,g.h,s.turns,bool(s.media->vector));
                if(tiles.size()!=s.detail.size())return 5;
                for(size_t i=0;i<tiles.size();++i){
                    auto p=s.detail[i].pixels.get();
                    if(CGImageGetWidth(p)!=tiles[i].w||CGImageGetHeight(p)!=tiles[i].h)return 6;
                }
                send(s.view,"display");
                auto prior=s.detail.front().pixels.get();
                auto scale=s.zoom;
                auto pan=s.pan;
                zoom(1.1);
                if(s.detail.empty()||s.detail.front().pixels.get()!=prior)return 20;
                send(s.view,"display");
                s.zoom=scale;s.pan=pan;
                invalidate();
                if(!s.detail.empty())return 21;
            }
            std::cout<<"Verified four zoom orientations on the AppKit event loop\n";
        }
        benchmark();
        if(!s.view||!s.report||!s.front.image||!s.status||!t.width||!t.height)return 3;
        if(send<long>(s.suite,"indexOfSelectedItem")!=0)return 4;
        for(long idx:{0L,1L,2L,0L}){
            send(s.isa,"selectItemAtIndex:",idx);
            bench_controls();
            auto expected=string(idx==1?"Instructions    Scalar":"Instructions    NEON");
            if(!send<BOOL>(send<id>(s.instructions,"stringValue"),"isEqualToString:",expected))return 8;
        }
        send(s.suite,"selectItemAtIndex:",1L);
        choose_suite();
        if(send<long>(s.suite,"indexOfSelectedItem")!=1||send<long>(s.format,"numberOfItems")!=11)return 5;
        s.running=true;bench_controls();
        if(send<BOOL>(s.suite,"isEnabled"))return 6;
        s.running=false;bench_controls();
        send(s.report,"close");
        benchmark();
        if(send<long>(s.suite,"indexOfSelectedItem")!=0||s.result||!send<BOOL>(s.suite,"isEnabled"))return 7;
        std::cout<<"AppKit viewer "<<s.front.width<<"x"<<s.front.height<<", CPV-2, thumbnail "<<t.width<<"x"<<t.height<<"\n";
        return 0;
    }
    send(ui().app,"run");
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
