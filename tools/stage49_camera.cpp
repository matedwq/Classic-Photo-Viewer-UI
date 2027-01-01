// Offline qualification. Input is one immutable RAW on stdin. With --samples,
// emit little-endian sensor words (uint16 or widened binary32 for FP24)
// on stdout for independent comparison.
#include "camera_raw.hpp"
#include "camera_package.hpp"
#include "cr2.hpp"
#include "dng.hpp"
#include "decode_policy.hpp"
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
    const bool arq=argc>2&&std::string_view(argv[2])=="--arq";
    std::vector<uint8_t> b;
    std::array<uint8_t,65536> chunk;
    while(auto n=std::fread(chunk.data(),1,chunk.size(),stdin)){
        if(b.size()+n>(arq?sony_arq_limit:256ull*1024*1024))return 2;
        b.insert(b.end(),chunk.data(),chunk.data()+n);
    }
    if(std::ferror(stdin)||b.empty())return 2;
    const std::string_view mode=argc>1?argv[1]:"";
    if(mode=="--scalar-view")cpv::decode_policy.scalar=true;
    Stream stream;
    stream.data=b;
    if(mode=="--sizes"){
        for(auto edge:{96u,128u,256u,512u,1024u}){
            for(bool seek:{false,true}){
                stream.transferred=0;
                stream.rewind();
                std::cerr<<edge<<" "<<(seek?"seek":"memory")<<" ";
                try{
                    auto start=Clock::now();
                    auto result=seek?decode_thumbnail_stream(stream,edge):decode_thumbnail(b,edge);
                    auto us=elapsed(start);
                    auto& im=result.bitmap;
                    if(!im.width||!im.height||im.width>edge||im.height>edge||
                       im.pixels.size()!=4ull*im.width*im.height)return 3;
                    std::cerr<<result.info.path<<" "<<stream.transferred<<" "<<us<<" "
                             <<im.width<<" "<<im.height<<" "<<digest(im.pixels)<<"\n";
                }catch(const std::exception& e){std::cerr<<"rejected "<<e.what()<<"\n";}
            }
        }
        return 0;
    }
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
            auto read=[arq](SceneBytes data){
                if(arq)return unpack_sony_arq(TiffInput(data));
                return has_cr2_signature(data)?raw::unpack_cr2(data):
                    has_dng_signature(data)?raw::unpack_dng(data):raw::unpack_camera(data);
            };
            auto s=[&]{
                if(b.size()<4||std::memcmp(b.data(),"PK\3\4",4))return read(b);
                layers::Archive zip{TiffInput(b)};
                layers::CameraPackage photo(zip);
                if(photo.member.empty())throw std::runtime_error("Missing camera member");
                return read(photo.original(zip));
            }();
            std::cerr<<"sensor "<<s.width<<" "<<s.height<<" "<<s.channels<<" "<<elapsed(start)<<"\n";
            auto log=[&](auto& v){for(auto a:v)std::cerr<<" "<<a;};
            std::cerr<<"levels "<<s.depth<<" "<<s.x<<" "<<s.y<<" "<<s.w<<" "<<s.h<<" "<<s.black.size();
            log(s.black);log(s.white);log(s.camera.neutral);log(s.camera.color[0]);std::cerr<<" mosaic ";
            if(s.xtrans)for(auto x:s.mosaic6)std::cerr<<x;
            else if(s.bayer)for(auto x:s.pattern)std::cerr<<x;
            else std::cerr<<"multi";
            std::cerr<<"\n";
            if(!s.floating.empty()){
                if(std::fwrite(s.floating.data(),sizeof(float),s.floating.size(),stdout)!=s.floating.size())return 4;
                return 0;
            }
            if(s.samples.empty()||std::fwrite(s.samples.data(),2,s.samples.size(),stdout)!=s.samples.size())return 4;
        }catch(const std::exception& e){std::cerr<<"sensor-error "<<e.what()<<"\n";}
    }else{
        try{
            auto start=Clock::now();
            bool preview=false;
            auto im=arq?decode_sony_arq(TiffInput(b)):decode_for_viewer(b,preview);
            auto us=elapsed(start);
            if(!im.width||!im.height||im.pixels.size()!=4ull*im.width*im.height)return 5;
            std::cerr<<(preview?"preview ":"viewer ")<<im.width<<" "<<im.height<<" "<<us<<" "<<digest(im.pixels)<<"\n";
        }catch(const std::exception& e){std::cerr<<"viewer-error "<<e.what()<<"\n";}
    }
}
