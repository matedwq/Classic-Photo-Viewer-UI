// Compare the seekable Explorer path with an ordinary in-memory decode.
// The fixture path is local and never included in the results.
#include "thumbnail_decode.hpp"
#include "heif_playback.hpp"
#include "png.hpp"
#include "heif_alpha.hpp"
#include <string_view>
#include <algorithm>
#include <fstream>
#include <iostream>
#include <stdexcept>
namespace {
struct Reader final:cpv::ThumbnailInputStream {
    std::vector<std::uint8_t> b;
    std::size_t pos{},total{};
    bool length(std::uint64_t& n)override{n=b.size();return true;}
    bool seek(std::uint64_t n)override{
        if(n>b.size())return false;
        pos=std::size_t(n);return true;
    }
    void rewind()override{pos=0;}
    cpv::ThumbnailReadResult read(std::span<std::uint8_t> out)override{
        const auto n=std::min({out.size(),b.size()-pos,std::size_t(8191)});
        std::copy_n(b.data()+pos,n,out.data());pos+=n;total+=n;
        return {n,pos==b.size()};
    }
};
}
int main(int argc,char** argv)try{
    if(argc!=2&&argc!=3)return 2;
    std::ifstream f(argv[1],std::ios::binary);
    Reader r;r.b.assign(std::istreambuf_iterator<char>(f),{});
    const bool predicted=argc==3&&std::string_view(argv[2])=="predicted";
    if(predicted){
        bool base=true;
        auto im=cpv::decode_heif_image_primary(r.b,&base);
        if(base||im.width!=1280||im.height!=720)return 6;
        std::cout<<"primary "<<im.width<<" "<<im.height<<" "<<cpv::image_crc32(im.pixels)<<"\n";
    }
    for(unsigned edge:{96,128,256,512,1024}){
        r.total=0;
        auto reference=cpv::decode_thumbnail(r.b,edge);
        auto candidate=cpv::decode_thumbnail_stream(r,edge);
        const auto& a=reference.bitmap;
        const auto& b=candidate.bitmap;
        if(a.width!=b.width||a.height!=b.height||a.has_alpha!=b.has_alpha||
           a.pixels!=b.pixels||candidate.info.path!=reference.info.path)return 3;
        if(predicted&&candidate.info.path!="heif-predicted")return 7;
        if(argc==3)std::cout<<a.width<<" "<<a.height<<" "<<cpv::image_crc32(a.pixels)<<" ";
        std::cout<<edge<<" "<<r.total<<" "<<r.b.size()<<" "<<candidate.info.path<<"\n";
    }
    if(cpv::heif_timed(r.b)){
        cpv::HeifPlayback play(r.b);
        for(unsigned n=0;n<1024;++n){
            if(!play.delay_ms()||play.image().pixels.empty())return 4;
            if(argc==3)std::cout<<play.image().width<<" "<<play.image().height<<" "<<cpv::image_crc32(play.image().pixels)<<" ";
            std::cout<<"frame "<<play.index()<<" "<<play.delay_ms()<<"\n";
            if(!play.advance()||play.completed_plays())break;
            if(n==1023)return 5;
        }
    }
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
