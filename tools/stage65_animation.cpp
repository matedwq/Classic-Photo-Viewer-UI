// Feed a verified animated file through the viewer and thumbnail entry points.
// Hash every presented frame outside the timed region, including hidden RGB.
#include "apng_playback.hpp"
#include "gif_playback.hpp"
#include "thumbnail_decode.hpp"
#include "webp_playback.hpp"
#include <array>
#include <chrono>
#include <cstdio>
#include <iostream>
#include <stdexcept>

namespace {
using namespace cpv;
using Clock=std::chrono::steady_clock;
using Data=std::vector<std::uint8_t>;
auto since(Clock::time_point t){
    return std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-t).count();
}
template<class Bitmap> std::uint64_t digest(const Bitmap& image,std::uint64_t seed=0){
    if(!image.width||!image.height||image.pixels.size()!=4ull*image.width*image.height)
        throw std::logic_error("Invalid bitmap");
    for(auto x:image.pixels)seed=seed*131+x;
    return seed;
}
template<class Factory> void play(const Data& data,Factory create){
    const auto tick=Clock::now();
    auto player=create();
    const auto prepare=since(tick);
    std::int64_t advance=0;
    std::uint64_t pixels=0;
    unsigned n=0;
    for(;;){
        if(player.index()!=n||n>=100)throw std::logic_error("Unexpected frame order");
        pixels=digest(player.image(),pixels*131+player.delay_ms());
        ++n;
        const auto t=Clock::now();
        auto moved=player.advance();
        advance+=since(t);
        if(!moved||player.completed_plays())break;
    }
    const auto t=Clock::now();
    const auto thumb=decode_thumbnail(data,256).bitmap;
    const auto thumbnail=since(t);
    std::cout<<n<<' '<<pixels<<' '<<digest(thumb)<<' '<<prepare<<' '<<advance<<' '<<thumbnail<<'\n';
}
}
int main()try{
    Data bytes;
    std::array<std::uint8_t,8192> chunk;
    while(auto n=std::fread(chunk.data(),1,chunk.size(),stdin)){
        if(bytes.size()+n>2000000)return 2;
        bytes.insert(bytes.end(),chunk.begin(),chunk.begin()+n);
    }
    if(bytes.empty()||std::ferror(stdin))return 2;
    if(bytes[0]=='G')play(bytes,[&]{bool partial=false;return GifPlayback(prepare_gif_viewer(bytes,partial));});
    else if(bytes[0]==137)play(bytes,[&]{bool partial=false;return ApngPlayback(prepare_apng_viewer(bytes,partial));});
    else play(bytes,[&]{return WebpPlayback(prepare_webp_viewer(Data(bytes)));});
    return 0;
}catch(const std::exception& e){
    std::cerr<<e.what()<<'\n';return 1;
}
