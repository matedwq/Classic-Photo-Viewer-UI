#include "image_decode.hpp"
#include "jpeg.hpp"
#include "png.hpp"
#include <array>
#include <algorithm>
#include <stdexcept>
namespace cpv {
Image decode_image(std::span<const std::uint8_t> b){
    if(b.size()>=2){
        if(b[0]=='B'&&b[1]=='M')return decode_bmp(b);
        if(b[0]==0xff&&b[1]==0xd8)return decode_jpeg(b);
    }
    constexpr std::array<std::uint8_t,8> png{137,80,78,71,13,10,26,10};
    if(b.size()>=png.size()&&std::equal(png.begin(),png.end(),b.begin()))return decode_png(b);
    throw std::runtime_error("Unsupported image signature");
}
}
