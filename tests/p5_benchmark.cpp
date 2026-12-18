// Linux P5 benchmark. Link the same file against each Release build.
#include <sys/resource.h>
#include <vector>
#include <cstdint>
#include <cstdlib>
#include "apng_playback.hpp"
#include "image_decode.hpp"
#include "jpeg.hpp"
#include "png.hpp"
#include "jxl.hpp"
#include "thumbnail_decode.hpp"
#include <algorithm>
#include <chrono>
#include <fstream>
#include <iostream>

namespace {
using namespace cpv;
using Bytes=std::span<const std::uint8_t>;
struct MemoryStream final:ThumbnailInputStream {
    Bytes bytes;
    std::size_t pos{};
    bool length(std::uint64_t& n)override{n=bytes.size();return true;}
    void rewind()override{pos=0;}
    ThumbnailReadResult read(std::span<std::uint8_t> out)override{
        const auto n=std::min(out.size(),bytes.size()-pos);
        std::copy_n(bytes.data()+pos,n,out.data());
        pos+=n;
        return {n,pos==bytes.size()};
    }
};
Image display(Bytes bytes,std::string_view& label){
    if(has_apng_control(bytes)){
        ApngPlayback animation(decode_apng(bytes));
        return animation.image();
    }
    if(bytes.size()>=2&&bytes[0]==255&&bytes[1]==216){
        auto result=decode_jpeg_for_display(bytes);
        if(result.partial)label="partial ";
        return std::move(result.image);
    }
    if(has_png_signature(bytes)){
        auto png=decode_png_for_display(bytes);
        if(png.partial)label="partial ";
        return std::move(png.image);
    }
    if(has_jxl_signature(bytes)){
        JxlPlayback animation(bytes);
        return animation.image();
    }
    bool preview=false;
    auto result=decode_for_viewer(bytes,preview);
    if(preview)label="preview ";
    return result;
}
}
int main(int argc,char** argv)try{
    if(argc!=4)return 2;
    const unsigned edge=std::stoul(argv[2]),repeats=std::stoul(argv[3]);
    std::ifstream f(argv[1],std::ios::binary|std::ios::ate);
    if(!f||f.tellg()<=0||f.tellg()>256*1024*1024)return 3;
    std::vector<std::uint8_t> original(static_cast<std::size_t>(f.tellg()));
    f.seekg(0);if(!f.read(reinterpret_cast<char*>(original.data()),original.size()))return 4;
    using Clock=std::chrono::steady_clock;
    std::vector<double> warm;
    for(unsigned run=0;run<=repeats;++run){
        auto start=Clock::now();
        std::vector<std::uint8_t> pixels;
        bool alpha=false;
        if(edge){
            MemoryStream stream;stream.bytes=original;
            auto bytes=read_thumbnail_input(stream);
            auto result=decode_thumbnail(bytes,edge);
            pixels=std::move(result.bitmap.pixels);
            alpha=result.bitmap.has_alpha;
        }else{
            std::string_view label;
            auto result=display(original,label);
#ifdef CPV_PREVIOUS
            for(std::size_t i=3;i<result.pixels.size();i+=4)if(result.pixels[i]!=255){alpha=true;break;}
#else
            alpha=has_transparency(result);
#endif
            pixels=std::move(result.pixels);
        }
        const double ms=std::chrono::duration<double,std::milli>(Clock::now()-start).count();
        if(!run){
            rusage r{};getrusage(RUSAGE_SELF,&r);
            std::uint64_t hash=14695981039346656037ull;
            for(auto v:pixels)hash=(hash^v)*1099511628211ull;
            std::cout<<ms<<" "<<r.ru_maxrss<<" "<<hash<<" "<<alpha<<" "<<pixels.size()<<" ";
        }else warm.push_back(ms);
    }
    std::sort(warm.begin(),warm.end());
    std::cout<<warm.at(warm.size()/2)<<"\n";
}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
