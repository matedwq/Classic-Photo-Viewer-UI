// Offline paired timing control. Keep sample construction, warm-up, and
// fingerprinting outside the timed operation. No changes to CPV-2 or CPV-3.
#include "benchmark_encode.hpp"
#include "jxl_internal.hpp"
#include "webp_lossless.hpp"
#include <chrono>
#include <iostream>
#include <span>
#include <vector>

namespace {
using Bytes=std::vector<std::uint8_t>;
std::uint64_t digest(std::span<const std::uint8_t> b){
    std::uint64_t h=1;
    for(auto x:b)h=h*131+x;
    return h;
}
Bytes vp8l(const cpv::bench::encode::Source& source){
    // Embed a signed cross-colour transform and subtract-green in a VP8L
    // stream. A single-symbol palette of coefficients covers the block map.
    auto riff=cpv::bench::encode::webp(source,false,1);
    if(riff.size()<26||riff[20]!=47||riff[25]&1)throw std::runtime_error("VP8L input");
    cpv::bench::encode::Bits bits;
    bits.b.assign(riff.begin()+20,riff.begin()+25);
    bits.put(1);bits.put(1,2);bits.put(3,3);bits.put(0);
    for(unsigned symbol:{253,23,207,255,0}){
        bits.put(5,3);bits.put(symbol,8);
    }
    bits.put(1);bits.put(2,2);
    for(auto it=riff.begin()+25;it!=riff.end();++it)bits.put(*it,8);
    return std::move(bits.b);
}
}
int main()try{
    using namespace cpv;
    using Clock=std::chrono::steady_clock;
    std::cin.sync_with_stdio(false);
    unsigned key,task;
    while(std::cin>>key>>task){
        if(task!=83||key>2)return 2;
        constexpr unsigned w=1603,h=1001;
        bench::encode::Source source{w,h,bench::Scene::landscape,{}};
        Bytes b;
        jxl::Planes planes(3);
        JxlInfo info;
        info.width=w;info.height=h;info.xyb=false;info.depth=12;info.transfer=1;
        if(key==0)b=vp8l(source);
        if(key==1)b=bench::encode::jxl(source,true);
        if(key==2){
            for(unsigned c=0;c<3;++c){
                auto& p=planes[c];
                p.w=w;p.h=h;p.allocate();
                for(unsigned i=0;i<w*h;++i){
                    auto code=bench::noise(i,c)&4095;
                    p.data[i]=int(code);
                    bench::encode::le(b,code,2);
                }
            }
        }
        std::cout<<b.size()<<' '<<digest(b)<<std::endl;
        unsigned next;
        while(std::cin>>next&&next){
            auto start=Clock::now();
            auto image=key==0?decode_webp_lossless(b):key==1?decode_jxl(b):jxl::colorDisplay(info,planes,{});
            auto elapsed=std::chrono::duration<double,std::milli>(Clock::now()-start).count();
            if(image.width!=w||image.height!=h||image.pixels.size()!=4ull*w*h)return 3;
            std::cout<<digest(image.pixels)<<' '<<elapsed<<std::endl;
        }
    }
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
