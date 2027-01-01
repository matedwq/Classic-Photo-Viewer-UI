// Offline byte comparison on Linux. Read one original from stdin and
// emit five width/height/pixels records, in increasing requested size.
#include "decode_policy.hpp"
#include "thumbnail_decode.hpp"
#include <array>
#include <cstdint>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string_view>
#include <vector>

int main(int argc,char** argv){
    if(argc>2||(argc==2&&std::string_view(argv[1])!="scalar"))return 2;
    const bool scalar=argc==2;
    cpv::ScopedDecodePolicy policy({scalar,scalar});
    std::ios::sync_with_stdio(false);
    std::vector<std::uint8_t> input{std::istreambuf_iterator<char>(std::cin),{}};
    if(input.empty())return 2;
    for(unsigned edge:{96,128,256,512,1024}){
        cpv::ThumbnailBitmap bitmap;
        try{bitmap=cpv::decode_thumbnail(input,edge).bitmap;}
        catch(const std::runtime_error&){bitmap={};}
        const std::array<std::uint32_t,2> size{bitmap.width,bitmap.height};
        if(size[0]>edge||size[1]>edge||size[0]*size[1]*4!=bitmap.pixels.size())return 3;
        std::cout.write(reinterpret_cast<const char*>(size.data()),sizeof(size));
        if(!bitmap.pixels.empty())
            std::cout.write(reinterpret_cast<const char*>(bitmap.pixels.data()),bitmap.pixels.size());
    }
    return std::cout?0:4;
}
