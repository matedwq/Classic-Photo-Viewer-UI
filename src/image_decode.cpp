#include "image_decode.hpp"
#include "jpeg.hpp"
#include <stdexcept>
namespace cpv {
Image decode_image(std::span<const std::uint8_t> b){
    if(b.size()>=2){
        if(b[0]=='B'&&b[1]=='M')return decode_bmp(b);
        if(b[0]==0xff&&b[1]==0xd8)return decode_jpeg(b);
    }
    throw std::runtime_error("Unsupported image signature");
}
}
