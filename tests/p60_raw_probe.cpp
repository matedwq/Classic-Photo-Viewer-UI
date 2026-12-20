// Offline qualification. Input is one immutable RAW on stdin. With --samples,
// emit little-endian sensor words on stdout for independent comparison.
#include "camera_raw.hpp"
#include "cr2.hpp"
#include "dng.hpp"
#include "image_decode.hpp"
#include "thumbnail_decode.hpp"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <iostream>
#include <string_view>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
namespace {
using namespace cpv;
using Clock = std::chrono::steady_clock;
struct Stream final : ThumbnailInputStream {
    std::span<const uint8_t> data;
    size_t offset{}, transferred{};
    bool length(uint64_t& n) override { n=data.size(); return true; }
    bool seek(uint64_t at) override {
        if(at>data.size())return false;
        offset=static_cast<size_t>(at);
        return true;
    }
    void rewind() override { offset=0; }
    ThumbnailReadResult read(std::span<uint8_t> out) override {
        auto n=std::min(out.size(),data.size()-offset);
        std::memcpy(out.data(),data.data()+offset,n);
        offset+=n;
        transferred+=n;
        return {n,offset==data.size()};
    }
};
auto elapsed(Clock::time_point start) {
    return std::chrono::duration_cast<std::chrono::microseconds>(Clock::now()-start).count();
}
uint64_t digest(std::span<const uint8_t> pixels){
    uint64_t sum=0;
    for(auto b:pixels)sum=sum*131+b;
    return sum;
}
}
int main(int argc,char** argv){
#ifdef _WIN32
    _setmode(_fileno(stdin),_O_BINARY);
    _setmode(_fileno(stdout),_O_BINARY);
#endif
    std::vector<uint8_t> b;
    std::array<uint8_t,65536> chunk;
    while(auto n=std::fread(chunk.data(),1,chunk.size(),stdin)){
        if(b.size()+n>256ull*1024*1024)return 2;
        b.insert(b.end(),chunk.data(),chunk.data()+n);
    }
    if(std::ferror(stdin)||b.empty())return 2;
    const std::string_view mode=argc>1?argv[1]:"";
    Stream stream;
    stream.data=b;
    try{
        auto start=Clock::now();
        auto thumb=decode_thumbnail_stream(stream,256);
        auto us=elapsed(start);
        auto& im=thumb.bitmap;
        if(!im.width||!im.height||im.width>256||im.height>256||im.pixels.size()!=4ull*im.width*im.height)return 3;
        std::cerr<<"thumb "<<thumb.info.path<<" "<<stream.transferred<<" "<<us<<" "<<im.width<<" "<<im.height<<" "<<digest(im.pixels)<<"\n";
    }catch(const std::exception& e){std::cerr<<"thumb-error "<<e.what()<<"\n";}
    if(mode=="--thumbnail")return 0;
    if(mode=="--samples"){
        try{
            auto start=Clock::now();
            auto s=has_cr2_signature(b)?raw::unpack_cr2(b):has_dng_signature(b)?raw::unpack_dng(b):raw::unpack_camera(b);
            std::cerr<<"sensor "<<s.width<<" "<<s.height<<" "<<s.channels<<" "<<elapsed(start)<<"\n";
            if(s.samples.empty()||std::fwrite(s.samples.data(),2,s.samples.size(),stdout)!=s.samples.size())return 4;
        }catch(const std::exception& e){std::cerr<<"sensor-error "<<e.what()<<"\n";}
    }else{
        try{
            auto start=Clock::now();
            bool preview=false;
            auto im=decode_for_viewer(b,preview);
            auto us=elapsed(start);
            if(!im.width||!im.height||im.pixels.size()!=4ull*im.width*im.height)return 5;
            std::cerr<<(preview?"preview ":"viewer ")<<im.width<<" "<<im.height<<" "<<us<<" "<<digest(im.pixels)<<"\n";
        }catch(const std::exception& e){std::cerr<<"viewer-error "<<e.what()<<"\n";}
    }
}
