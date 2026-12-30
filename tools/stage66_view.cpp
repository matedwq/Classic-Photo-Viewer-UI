// Probe the JPEG document entry point used by both desktop viewers.
// The strict generic decoder intentionally does not recover standalone JPEG.
#include "photo_detail.hpp"
#include <iostream>
#include <iterator>
#include <vector>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
int main(){
#ifdef _WIN32
    _setmode(_fileno(stdin),_O_BINARY);
#endif
    std::ios::sync_with_stdio(false);
    std::vector<std::uint8_t> b(std::istreambuf_iterator<char>(std::cin),{});
    try{
        std::shared_ptr<const cpv::PhotoDetail> detail;
        auto result=cpv::open_jpeg_view(b,detail);
        const auto& image=result.image;
        if(!image.width||!image.height||image.pixels.size()!=std::size_t(image.width)*image.height*4)return 2;
        std::uint64_t digest=0;
        for(auto x:image.pixels)digest=digest*131+x;
        std::cout<<(result.partial?"partial":"image")<<' '<<image.width<<'x'<<image.height<<' '<<digest<<'\n';
    }catch(const std::runtime_error&){
        std::cout<<"fail - -\n";
    }
}
