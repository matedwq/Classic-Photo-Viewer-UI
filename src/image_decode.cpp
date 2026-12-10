#include "image_decode.hpp"
#include "jpeg.hpp"
#include "tiff.hpp"
#include "png.hpp"
#include "gif_playback.hpp"
#include "webp_playback.hpp"
#include <array>
#include <algorithm>
#include <stdexcept>
namespace cpv {
bool has_gif_signature(std::span<const std::uint8_t> b) noexcept{
    return b.size()>=6&&b[0]=='G'&&b[1]=='I'&&b[2]=='F'&&b[3]=='8'&&
           (b[4]=='7'||b[4]=='9')&&b[5]=='a';
}
Image decode_image(std::span<const std::uint8_t> b){
    if(b.size()>=2){
        if(b[0]=='B'&&b[1]=='M')return decode_bmp(b);
        if(b[0]==0xff&&b[1]==0xd8)return decode_jpeg(b);
    }
    if(b.size()>=4&&
       ((b[0]=='I'&&b[1]=='I'&&(b[2]==42||b[2]==43)&&b[3]==0)||
        (b[0]=='M'&&b[1]=='M'&&b[2]==0&&(b[3]==42||b[3]==43))))
        return decode_tiff(b);
    constexpr std::array<std::uint8_t,8> png{137,80,78,71,13,10,26,10};
    if(b.size()>=png.size()&&std::equal(png.begin(),png.end(),b.begin()))return decode_png(b);
    if(has_gif_signature(b)){GifPlayback p(decode_gif(b));return p.image();}
    if(has_webp_signature(b)){
        const auto c=parse_webp(b);
        if(c.animated){WebpPlayback p(decode_webp_animation(b));return p.image();}
        return decode_webp_frame(b,c.frames.front());
    }
    throw std::runtime_error("Unsupported image signature");
}
}
