#include "gif_playback.hpp"
#include "webp_playback.hpp"
#include "thumbnail_decode.hpp"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <stdexcept>

using namespace cpv;
template<class Player>
void check_playback(Player player,std::size_t frames){
    if(frames<2)throw std::runtime_error("Not animated");
    const auto first=player.image();
    bool changed=false;
    for(std::size_t i=0;i<frames;++i){
        if(i&&!player.advance())throw std::runtime_error("Early stop");
        const auto& image=player.image();
        if(player.index()!=i||!player.delay_ms()||image.width!=first.width||image.height!=first.height||
           image.pixels.size()!=std::size_t(first.width)*first.height*4)throw std::runtime_error("Canvas");
        changed|=image.pixels!=first.pixels;
    }
    const bool restart=player.advance();
    if(player.completed_plays()!=1||(restart?(player.index()!=0||player.image().pixels!=first.pixels):
       (!player.finished()||player.index()!=frames-1)))throw std::runtime_error("Loop boundary");
    std::cout<<frames<<' '<<first.width<<' '<<first.height<<' '<<changed<<' '<<restart<<' ';
}
int main(int argc,char** argv)try{
    if(argc!=2)return 2;
    std::ifstream f(argv[1],std::ios::binary|std::ios::ate);
    if(!f||f.tellg()<=0||f.tellg()>64*1024*1024)return 3;
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(f.tellg()));
    f.seekg(0);
    if(!f.read(reinterpret_cast<char*>(bytes.data()),bytes.size()))return 4;
    if(bytes[0]=='G'){
        auto a=decode_gif(bytes);
        auto count=a.frames.size();
        check_playback(GifPlayback(std::move(a)),count);
    }else{
        auto a=decode_webp_animation(bytes);
        auto count=a.frames.size();
        check_playback(WebpPlayback(std::move(a)),count);
    }
    auto thumb=decode_thumbnail(bytes,256);
    if(!thumb.bitmap.width||!thumb.bitmap.height)throw std::runtime_error("Thumbnail");
    std::cout<<thumb.info.path<<'\n';
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
