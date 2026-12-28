// Feed one verified corpus file via stdin. The six triples are display and
// 96, 128, 256, 512 and 1024 px thumbnails (geometry, BGRA checksum, µs).
// --artwork also reports the viewer's representation before the six triples.
// Times include the checksum. Use the platform benchmarks for comparisons.
#include "image_decode.hpp"
#include "apng_playback.hpp"
#include "scene.hpp"
#include "thumbnail_decode.hpp"
#include <chrono>
#include <cstring>
#include <algorithm>
#include <array>
#include <cstdio>
#include <iterator>
#include <stdexcept>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
#include <iostream>
#include <optional>
#include <string>
namespace {
using namespace cpv;
struct Stream final : ThumbnailInputStream {
    SceneBytes b;
    std::size_t pos{}, bytes{};
    bool length(std::uint64_t &n) override {
        n = b.size();
        return true;
    }
    void rewind() override { pos = 0; }
    bool seek(std::uint64_t x) override {
        if (x > b.size())
            return false;
        pos = x;
        return true;
    }
    ThumbnailReadResult read(std::span<std::uint8_t> dst) override {
        auto n = std::min(b.size() - pos, dst.size());
        if (n)
            std::memcpy(dst.data(), b.data() + pos, n);
        pos += n;
        bytes += n;
        return {n, pos == b.size()};
    }
};
using Clock = std::chrono::steady_clock;
auto elapsed(Clock::time_point start) {
    return std::chrono::duration_cast<std::chrono::microseconds>(Clock::now() - start).count();
}
template <class T> auto hash(const T &image) {
    if (!image.width || !image.height || image.pixels.size() != std::size_t(image.width) * image.height * 4)
        throw std::runtime_error("geometry");
    std::uint64_t sum = 0;
    for (auto x : image.pixels)
        sum = sum * 131 + x;
    return sum;
}
} // namespace

int main(int argc,char** argv) {
    using namespace cpv;
    const bool large=argc==2&&std::strcmp(argv[1],"--large-flat-stream")==0;
    const bool artwork=argc==2&&std::strcmp(argv[1],"--artwork")==0;
    const bool motion=argc==2&&std::strcmp(argv[1],"--motion")==0;
    const bool compare=motion||artwork||(argc==2&&std::strcmp(argv[1],"--compare-memory")==0);
    if(argc!=1&&!large&&!compare)return 2;
    ThumbnailLimits limits;
    limits.large_flat_stream=large;
#ifdef _WIN32
    _setmode(_fileno(stdin),_O_BINARY);
#endif
    std::vector<std::uint8_t> bytes;
    std::array<std::uint8_t, 8192> block;
    while (auto n=std::fread(block.data(),1,block.size(),stdin)) {
        if (bytes.size()+n>(large?384u:128u)*1024*1024) return 2;
        bytes.insert(bytes.end(),block.begin(),block.begin()+n);
    }
    if (std::ferror(stdin) || bytes.empty()) return 2;
    bool ok=true;
    auto start=Clock::now();
    try {
        Image image;
        if(artwork){
            if(scene_signature(bytes)){
                ScenePlayback p(bytes);
                image=p.take_still();
                std::cout<<(p.saved_composite()?"merged":p.preview()?"preview":"layers")<<' ';
            }else{
                bool preview=false,merged=false;
                image=decode_for_viewer(bytes,preview,nullptr,nullptr,&merged);
                std::cout<<(preview?"preview":merged?"merged":"image")<<' ';
            }
        }else if(motion&&has_apng_control(bytes)){
            bool recovered=false;
            ApngPlayback player(prepare_apng_viewer(bytes,recovered));
            if(recovered)throw std::runtime_error("partial APNG");
            image=player.image();
        }else image=decode_image(bytes);
        std::cout<<image.width<<"x"<<image.height<<' '<<hash(image)<<' '<<elapsed(start);
    } catch (const std::exception&) {
        if(artwork)std::cout<<"fail ";
        std::cout<<"- - -";
        ok=false;
    }
    for (unsigned edge:{96,128,256,512,1024}) {
        Stream stream;
        stream.b=bytes;
        std::optional<DecodedThumbnail> memory;
        if(compare)try{memory=decode_thumbnail(bytes,edge,limits);}catch(const std::exception&){}
        start=Clock::now();
        try {
            auto result=decode_thumbnail_stream(stream,edge,limits);
            auto& image=result.bitmap;
            if (std::max(image.width,image.height)>edge) return 2;
            if(compare&&(!memory||memory->bitmap.width!=image.width||memory->bitmap.height!=image.height||
                          memory->bitmap.pixels!=image.pixels))return 3;
            std::cout<<' '<<image.width<<"x"<<image.height<<' '<<hash(image)<<' '<<elapsed(start);
        } catch (const std::exception&) {
            if(compare&&memory)return 3;
            std::cout<<" - - -";
            ok=false;
        }
    }
    std::cout<<"\n";
    if (ok && bytes.size()>=4 && !std::memcmp(bytes.data(),"Sfff",4)) {
        auto document=parse_scene(bytes);
        std::cerr<<"pages "<<document.pages;
        for (unsigned i=0;i<document.pages;++i)
            std::cerr<<" "<<hash(document.draw(i,0));
        std::cerr<<"\n";
    }
    return ok?0:1;
}
