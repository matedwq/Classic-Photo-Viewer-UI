#include "dng.hpp"
#include "cr2.hpp"
#include "camera_raw.hpp"
#include "jxl.hpp"
#include "image_decode.hpp"
#include "jpeg.hpp"
#include "tiff.hpp"
#include "png.hpp"
#include "gif_playback.hpp"
#include "webp_playback.hpp"
#include "heif_alpha.hpp"
#include "avif_raster.hpp"
#include "bmff.hpp"
#include <array>
#include <algorithm>
#include <stdexcept>
namespace cpv {
bool has_gif_signature(std::span<const std::uint8_t> b) noexcept{
    return b.size()>=6&&b[0]=='G'&&b[1]=='I'&&b[2]=='F'&&b[3]=='8'&&
           (b[4]=='7'||b[4]=='9')&&b[5]=='a';
}
Image decode_image(std::span<const std::uint8_t> b){
    if(has_jxl_signature(b))return decode_jxl(b);
    if(b.size()>=2){
        if(b[0]=='B'&&b[1]=='M')return decode_bmp(b);
        if(b[0]==0xff&&b[1]==0xd8)return decode_jpeg(b);
    }
    if(has_cr2_signature(b))return decode_cr2(b);
    if(!camera_signature(b).empty())return decode_camera(b);
    if(b.size()>=4&&
       ((b[0]=='I'&&b[1]=='I'&&(b[2]==42||b[2]==43)&&b[3]==0)||
        (b[0]=='M'&&b[1]=='M'&&b[2]==0&&(b[3]==42||b[3]==43))))
        return has_dng_signature(b)?decode_dng(b):decode_tiff(b);
    constexpr std::array<std::uint8_t,8> png{137,80,78,71,13,10,26,10};
    if(b.size()>=png.size()&&std::equal(png.begin(),png.end(),b.begin()))return decode_png(b);
    if(has_gif_signature(b)){GifPlayback p(decode_gif(b));return p.image();}
    if(has_webp_signature(b)){
        const auto c=parse_webp(b);
        if(c.animated){WebpPlayback p(decode_webp_animation(b));return p.image();}
        return decode_webp_frame(b,c.frames.front());
    }
    // BMFF dispatch is deliberately restricted to a first ftyp box. The
    // full bounded parser, not a filename or an unchecked major brand,
    // validates all brands and sizes before admitting a still HEIF/AVIF image.
    if(b.size()>=8&&b[4]=='f'&&b[5]=='t'&&b[6]=='y'&&b[7]=='p'){
        const auto container=parse_bmff(b);
        if(container.sequence_brand)
            throw std::runtime_error("Unsupported HEIF/BMFF codec or sequence");
        if(container.av1_brand)return decode_avif_image_primary(b);
        if(!container.heif_brand)
            throw std::runtime_error("Unsupported HEIF/BMFF codec or sequence");
        return decode_heif_image_primary(b);
    }
    throw std::runtime_error("Unsupported image signature");
}
}
