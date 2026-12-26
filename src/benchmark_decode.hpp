#pragma once
#include "benchmark.hpp"
#include "apng_playback.hpp"
#include "gif_playback.hpp"
#include "webp_playback.hpp"
#include "image_decode.hpp"
#include "thumbnail_decode.hpp"
#include <algorithm>
#include <stdexcept>
#include <cstring>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <psapi.h>
#elif defined(__APPLE__)
#include <mach/mach.h>
#include <sys/resource.h>
#elif defined(__linux__)
#include <cstdio>
#include <unistd.h>
#endif
namespace cpv::bench::detail {
inline double now(){
#ifdef _WIN32
    static const double scale=[](){
        LARGE_INTEGER freq{};
        if(!QueryPerformanceFrequency(&freq))throw std::runtime_error("Timer unavailable");
        return 1000.0/double(freq.QuadPart);
    }();
    LARGE_INTEGER t{};
    QueryPerformanceCounter(&t);
    return t.QuadPart*scale;
#else
    return std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count();
#endif
}
inline void check(std::stop_token stop){if(stop.stop_requested())throw Cancelled{};}
struct Input final: ThumbnailInputStream {
    View data;
    std::size_t pos{};
    void rewind() override{pos=0;}
    bool length(std::uint64_t& n) override{n=data.size();return true;}
    bool seek(std::uint64_t n) override{if(n>data.size())return false;pos=n;return true;}
    ThumbnailReadResult read(std::span<std::uint8_t> dst) override{
        auto n=std::min(data.size()-pos,dst.size());
        if(n)std::memcpy(dst.data(),data.data()+pos,n);
        pos+=n;
        return {n,pos==data.size()};
    }
};
// Two interleaved 64-bit sums. Read every byte, including alpha, in display order.
// Fingerprints are correctness checks only. Input integrity uses pinned SHA-256.
struct Digest {
    std::uint64_t a=314159265,b=271828182;
    void observe(View v){
        std::size_t i=0;
        for(;i+16<=v.size();i+=16){
            std::uint64_t x,y;
            std::memcpy(&x,v.data()+i,8);std::memcpy(&y,v.data()+i+8,8);
            a=(a^x)*0x9e3779b185ebca87ULL;
            b=(b^y)*0xc2b2ae3d27d4eb4fULL;
        }
        for(;i<v.size();++i)a=(a^v[i])*1099511628211ULL;
    }
    std::uint64_t value()const{return a^(b*0x165667b19e3779f9ULL);}
};
inline std::uint64_t memory(bool peak){
#ifdef _WIN32
    PROCESS_MEMORY_COUNTERS counters{sizeof(PROCESS_MEMORY_COUNTERS)};
    if(!GetProcessMemoryInfo(GetCurrentProcess(),&counters,sizeof(counters)))return 0;
    return peak?counters.PeakWorkingSetSize:counters.WorkingSetSize;
#elif defined(__APPLE__)
    if(peak){
        rusage usage{};
        if(!getrusage(RUSAGE_SELF,&usage))return usage.ru_maxrss;
    }
    mach_task_basic_info_data_t info{};
    mach_msg_type_number_t count=MACH_TASK_BASIC_INFO_COUNT;
    if(task_info(mach_task_self(),MACH_TASK_BASIC_INFO,reinterpret_cast<task_info_t>(&info),&count)==KERN_SUCCESS)
        return info.resident_size;
    return 0;
#elif defined(__linux__)
    (void)peak;
    unsigned long pages=0;
    if(auto f=std::fopen("/proc/self/statm","r")){
        if(std::fscanf(f,"%*s %lu",&pages)!=1)pages=0;
        std::fclose(f);
    }
    return std::uint64_t(pages)*sysconf(_SC_PAGESIZE);
#else
    (void)peak;
    return 0;
#endif
}
struct Trial {
    std::uint64_t resident{};
    double began{};
    void sample(){resident=std::max(resident,memory(false));}
    double ms{};
    Digest pixels;
    void observe(const Case& c,const Image& im){
        if(im.width!=c.w||im.height!=c.h||im.pixels.size()!=4ull*c.w*c.h)
            throw std::runtime_error("Unexpected image dimensions or preview");
        sample();
        pixels.observe(im.pixels);
    }
    template<class Player> void play(const Case& c,Player p,double start,std::stop_token stop){
        ms=now()-start;
        for(unsigned i=0;i<c.frames;++i){
            check(stop);
            if(i){
                const auto before=now();
                if(!p.advance()||p.index()!=i)throw std::runtime_error("Animation frame sequence");
                ms+=now()-before;
            }
            observe(c,p.image());
        }
    }
};
inline Trial decode(View data,const Case& c,Task task,std::stop_token stop){
    Trial t;
    check(stop);
    const auto start=t.began=now();
    if(task==thumb){
        Input in;in.data=data;
        auto result=decode_thumbnail_stream(in,256);
        t.ms=now()-start;
        const auto& im=result.bitmap;
        const auto size=thumbnail_size(c.w,c.h,256);
        if(im.width!=size.width||im.height!=size.height||im.pixels.size()!=4ull*im.width*im.height)
            throw std::runtime_error("Thumbnail dimensions");
        t.sample();
        t.pixels.observe(im.pixels);
    }else if(task==photo){
        auto im=decode_image(data);
        t.ms=now()-start;
        t.observe(c,im);
    }else{
        auto play=[&](auto anim,auto make){
            if(anim.frames.size()!=c.frames)throw std::runtime_error("Frame count mismatch");
            t.play(c,make(std::move(anim)),start,stop);
        };
        if(c.format==7)play(decode_gif(data),[](Gif a){return GifPlayback(std::move(a));});
        else if(c.format==8)play(prepare_webp_playback(data),[](WebpAnimation a){return WebpPlayback(std::move(a));});
        else play(decode_apng(data),[](Apng a){return ApngPlayback(std::move(a));});
    }
    return t;
}
}
