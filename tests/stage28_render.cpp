// One source for the old and new builds. Frames stay in memory. Hashing,
// setup and the first round are outside the timed intervals.
#include "gif_playback.hpp"
#include "apng_canvas.hpp"
#include "apng_playback.hpp"
#include "webp_canvas.hpp"
#include "svg.hpp"
#include "scene.hpp"
#include "thumbnail_rows.hpp"
#include <chrono>
#include <algorithm>
#include <iostream>
#include <string>
#include <stdexcept>
using namespace cpv;
namespace {
template<class F> void measure(const char* name,F render){
    std::uint64_t hash=0;
    std::vector<long long> times;
    for(int sample=0;sample<10;++sample){
        auto start=std::chrono::steady_clock::now();
        const auto& image=render();
        auto ns=std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now()-start).count();
        std::uint64_t value=0;
        for(auto p:image.pixels)value=value*31+p;
        if(sample&&value!=hash)throw std::runtime_error("unstable animation pixels");
        hash=value;
        if(sample)times.push_back(ns);
    }
    std::sort(times.begin(),times.end());
    std::cout<<name<<" "<<times[times.size()/2]<<" "<<hash<<"\n";
}
constexpr unsigned w=1280,h=720,n=w*h;
}
int main(){
    Gif g;g.width=w;g.height=h;g.frames.emplace_back();
    auto& f=g.frames.front();f.image={w,h,{}};
    for(unsigned j=0;j<256;++j)f.palette.push_back({std::uint8_t(j),std::uint8_t(255-j),43,255});
    for(unsigned i=0;i<n;++i)f.indices.push_back(std::uint8_t(i*7));
    GifCanvas gif(g);
    measure("GIF",[&]()->const Image&{return gif.show(f);});
    ApngCanvas a(w,h);
    ApngFrame patch;
    patch.image={w,h,std::vector<std::uint8_t>(4*n,91)};
    patch.dispose=ApngDispose::previous;patch.blend=ApngBlend::source;
    measure("APNG",[&]()->const Image&{return a.show(patch);});
    WebpCanvas web(w,h);
    WebpAnimationFrame base;base.image=patch.image;base.no_blend=true;
    WebpAnimationFrame delta=base;delta.no_blend=false;delta.alpha_hint=true;
    for(unsigned i=0;i<n;++i)delta.image.pixels[4*i+3]=(i%256<96?0:i%256<248?255:117);
    measure("WebP",[&]()->const Image&{web.show(base);return web.show(delta);});
    std::string held=R"({"w":512,"h":512,"ip":0,"op":60,"fr":30,"layers":[{"ty":1,"sw":512,"sh":512,"sc":"#dd8833"}]})";
    ScenePlayback hold(std::span<const std::uint8_t>{reinterpret_cast<const std::uint8_t*>(held.data()),held.size()});
    measure("Hold",[&]()->const Image&{if(!hold.advance())throw std::runtime_error("Lottie hold");return hold.image();});
    std::string svg="<svg width='512' height='512'><rect fill='blue' width='512' height='512'/><g>";
    for(unsigned j=0;j<16;++j)svg+="<path fill='red' transform='translate(0 "+std::to_string(j*32)+
        ")' d='M0 0 Q200 64 512 0 L512 10 Q180 72 0 10Z'/>";
    svg+="</g></svg>";
    // A repeating motion with equal positions keeps the workload deterministic.
    svg.insert(svg.find("<g>")+3,"<animateTransform attributeName='transform' type='translate' from='0 0' to='0 0' dur='1s' repeatCount='indefinite'/>");
    std::span<const std::uint8_t> input{reinterpret_cast<const std::uint8_t*>(svg.data()),svg.size()};
    Image first;read_svg(input,&first,0);
    SvgPlayback motion(input,std::move(first));
    measure("SVG",[&]()->const Image&{if(!motion.advance())throw std::runtime_error("SVG motion");return motion.image();});
    measure("Thumbnail",[&](){Image thumb;read_svg(input,&thumb,128);return thumb;});
    // Change the input pixels/positions on every step. Hash the complete
    // sequence outside the timed region for cross-version verification.
    auto track=[](const char* name,auto& playback){
        std::vector<long long> times;
        std::uint64_t hash=0;
        for(int i=0;i<32;++i){
            auto begin=std::chrono::steady_clock::now();
            if(!playback.advance())throw std::runtime_error("timeline ended");
            auto& im=playback.image();
            auto end=std::chrono::steady_clock::now();
            if(i)times.push_back(std::chrono::duration_cast<std::chrono::nanoseconds>(end-begin).count());
            for(auto p:im.pixels)hash=hash*31+p;
        }
        std::sort(times.begin(),times.end());
        std::cout<<name<<" "<<times[times.size()/2]<<" "<<hash<<"\n";
    };
    Apng movie;movie.width=w;movie.height=h;
    movie.frames={patch,patch,patch};
    for(unsigned j=0;j<n;++j){
        movie.frames[1].image.pixels[j*4]=std::uint8_t(j);
        movie.frames[2].image.pixels[j*4+1]=std::uint8_t(255-j);
    }
    ApngPlayback flip(std::move(movie));
    track("APNGPlay",flip);
    auto pos=svg.find("to='0 0'");
    svg.replace(pos,8,"to='40 0'");
    read_svg(input={reinterpret_cast<const std::uint8_t*>(svg.data()),svg.size()},&first,0);
    SvgPlayback slide(input,std::move(first));
    track("SVGMotion",slide);
    std::string tween=R"({"w":512,"h":512,"ip":0,"op":60,"fr":30,"layers":[{"ty":1,"ks":{"p":{"k":[{"t":0,"s":[0,0]},{"t":59,"s":[256,256]}]}},"sw":256,"sh":256,"sc":"#dd8833"}]})";
    ScenePlayback move(std::span<const std::uint8_t>{reinterpret_cast<const std::uint8_t*>(tween.data()),tween.size()});
    track("LottieMotion",move);
    // Identical 12 MP inputs and band boundaries on both revisions.
    auto shrink=[]<unsigned step>(const char* label){
        constexpr unsigned width=4000,height=3000,pitch=step*width+7;
        std::vector<std::uint8_t> data(pitch*height);
        unsigned state=17;
        for(auto& byte:data){state=state*1664525+1013904223;byte=std::uint8_t(state>>24);}
        measure(label,[&]{
            ThumbnailRows rows(width,height,256,{},{},true);
            for(unsigned y=0;y<height;y+=256)
                rows.batch<step,false>(std::span(data).subspan(y*pitch),pitch,std::min(256u,height-y));
            return rows.finish();
        });
    };
    shrink.operator()<3>("BGR");
    shrink.operator()<4>("BGRX");
}
