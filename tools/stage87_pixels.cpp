// Offline differential replay for a single public sample. Feed one file on
// stdin. Hash the binary stream outside this process. No output files.
#include "avif_playback.hpp"
#include "decode_policy.hpp"
#include "heif_playback.hpp"
#include "image_decode.hpp"
#include "jxl.hpp"
#include "thumbnail_decode.hpp"
#include <iostream>
#include <iterator>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
namespace {
using namespace cpv;
void word(unsigned n){
    for(unsigned i=0;i<4;++i)std::cout.put(char((n>>(8*i))&255));
}
template<class T>void write(const T& image,unsigned delay=0){
    word(image.width);word(image.height);word(delay);
    std::cout.write(reinterpret_cast<const char*>(image.pixels.data()),std::streamsize(image.pixels.size()));
}
template<class T>void playback(T player){
    unsigned frames=0;
    do{
        write(player.image(),player.delay_ms());
        ++frames;
        if(frames>2048)throw std::runtime_error("Animation limit");
    }while(player.advance()&&player.index()!=0);
    std::cerr<<frames;
}
}
int main(int argc,char**){
#ifdef _WIN32
    _setmode(_fileno(stdin),_O_BINARY);_setmode(_fileno(stdout),_O_BINARY);
#endif
    std::cin.sync_with_stdio(false);
    ScopedDecodePolicy policy({argc>1,argc>1});
    std::vector<std::uint8_t> b(std::istreambuf_iterator<char>(std::cin),{});
    try{
        auto im=decode_image(b);
        write(im);
        std::cerr<<im.width<<'x'<<im.height;
    }catch(const std::exception&){word(0);std::cerr<<'-';}
    for(unsigned edge:{96,128,256,512,1024}){
        try{
            auto thumb=decode_thumbnail(b,edge);
            write(thumb.bitmap);
            std::cerr<<' '<<thumb.bitmap.width<<'x'<<thumb.bitmap.height;
        }catch(const std::exception&){word(0);std::cerr<<" -";}
    }
    std::cerr<<' ';
    try{
        if(has_jxl_signature(b)&&jxl_info(b).animated)playback(JxlPlayback(b));
        else if(avif_kind(b)==AvifKind::sequence)playback(AvifPlayback(b));
        else if(heif_timed(b))playback(HeifPlayback(b));
        else std::cerr<<0;
    }catch(const std::exception&){word(0);std::cerr<<'-';}
    std::cerr<<'\n';
    return std::cout?0:1;
}
