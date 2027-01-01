// Feed one original on stdin and compare the output byte for byte across
// builds. The record includes the geometry and partial/reduced status.
#include "decode_policy.hpp"
#include "jpeg.hpp"
#include <array>
#include <iostream>
#include <iterator>
#include <string_view>
#include <vector>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

int main(int argc,char** argv)try{
    if(argc>2||(argc==2&&std::string_view(argv[1])!="scalar"))return 2;
#ifdef _WIN32
    _setmode(_fileno(stdin),_O_BINARY);
    _setmode(_fileno(stdout),_O_BINARY);
#endif
    std::ios::sync_with_stdio(false);
    std::vector<std::uint8_t> data{std::istreambuf_iterator<char>(std::cin),{}};
    if(data.empty()||std::cin.bad())return 3;
    cpv::ScopedDecodePolicy policy({argc==2,argc==2});
    auto result=cpv::decode_jpeg_for_display(data);
    const auto& im=result.image;
    if(!im.width||!im.height||im.pixels.size()!=4ull*im.width*im.height)return 4;
    const std::array<std::uint32_t,4> header{im.width,im.height,result.reduction,result.partial};
    std::cout.write(reinterpret_cast<const char*>(header.data()),sizeof(header));
    std::cout.write(reinterpret_cast<const char*>(im.pixels.data()),std::streamsize(im.pixels.size()));
    return std::cout?0:5;
}catch(const std::exception& e){
    std::cerr<<e.what()<<'\n';
    return 1;
}
