// One external sample per process. Send bytes on stdin. Exercise the same
// public entry points as the viewer and a seekable thumbnail provider.
#include "image_decode.hpp"
#include "scene.hpp"
#include "svg.hpp"
#include "png.hpp"
#include "thumbnail_decode.hpp"
#include <algorithm>
#include <array>
#include <chrono>
#include <cstring>
#include <iostream>
#include <iterator>
#include <stdexcept>
using namespace cpv;
using Clock=std::chrono::steady_clock;
struct Input final:ThumbnailInputStream{
    SceneBytes bytes;
    std::size_t pos{};
    bool length(std::uint64_t& n)override{n=bytes.size();return true;}
    void rewind()override{pos=0;}
    bool seek(std::uint64_t i)override{if(i>bytes.size())return false;pos=i;return true;}
    ThumbnailReadResult read(std::span<std::uint8_t> dst)override{
        auto n=std::min(dst.size(),bytes.size()-pos);
        if(n)std::memcpy(dst.data(),bytes.data()+pos,n);
        pos+=n;return{n,pos==bytes.size()};
    }
};
void check(bool ok){if(!ok)throw std::runtime_error("mismatch");}
int main(int argc,char** argv)try{
    std::vector<std::uint8_t> b(std::istreambuf_iterator<char>(std::cin),{});
    if(argc>1){
        if(!scene_signature(b)){std::cout<<"still";return 0;}
        ScenePlayback p(b);
        auto meta=parse_scene(b);
        if(meta.preview){std::cout<<"poster";return 0;}
        if(meta.frames<=1){std::cout<<"still";return 0;}
        std::uint64_t ns=0,late=0;
        if(meta.frames>200000){std::cout<<"open-ended";return 0;}
        auto first=p.image().pixels;
        for(unsigned i=0;i<meta.frames;++i){
            check(i==p.index() && p.image().width && p.image().height && !p.image().pixels.empty());
            auto time=p.presentation_ns();
            check(time && time<=3600000000000ull);
            ns+=time;
            auto start=Clock::now();
            bool step=p.advance();
            late+=std::uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-start).count())>time;
            if(i+1<meta.frames)check(step && p.completed_plays()==0);
            else{
                check(p.completed_plays()==1 && step==(meta.plays!=1));
                if(step)check(!p.index() && first==p.image().pixels);
            }
        }
        std::cout<<"cycle "<<meta.frames<<" "<<ns<<" "<<late<<" "<<meta.plays;
        return 0;
    }
    auto frame=decode_image(b);
    check(frame.width && frame.height && frame.pixels.size()==std::size_t(frame.width)*frame.height*4);
    std::cout<<frame.width<<" "<<frame.height<<" "<<image_crc32(frame.pixels)<<std::flush;
    for(auto edge:{96,128,256,512,1024}){
        auto a=decode_thumbnail(b,edge).bitmap;
        Input stream;stream.bytes=b;
        auto c=decode_thumbnail_stream(stream,edge).bitmap;
        check(a.width && a.height && std::max(a.width,a.height)<=unsigned(edge) && a.width==c.width && a.height==c.height &&
            a.pixels==c.pixels && a.pixels.size()==std::size_t(a.width)*a.height*4);
        std::cout<<" "<<image_crc32(a.pixels)<<std::flush;
    }
}catch(const std::exception& e){std::cerr<<e.what();return 1;}
