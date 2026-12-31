// Read a single JPEG XL file and check native resizing against fresh decodes.
#include "thumbnail_decode.hpp"
#include <iostream>
#include <iterator>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
int main()try{
#ifdef _WIN32
    _setmode(_fileno(stdin),_O_BINARY);
#endif
    using namespace cpv;
    std::vector<unsigned char> bytes(std::istreambuf_iterator<char>(std::cin),{});
    ThumbnailLimits limits;limits.large_flat_stream=true;
    Image retained;
    auto first=decode_thumbnail(bytes,256,limits,{},nullptr,&retained);
    std::cout<<first.info.path<<" "<<retained.pixels.size()<<" ";
    if(!retained.pixels.empty()){
        for(auto edge:{96u,128u,256u,512u,1024u}){
            auto hit=make_thumbnail(retained,edge);
            auto fresh=decode_thumbnail(bytes,edge,limits);
            auto& ref=fresh.bitmap;
            if(hit.width!=ref.width||hit.height!=ref.height||hit.has_alpha!=ref.has_alpha||hit.pixels!=ref.pixels){
                std::cerr<<"different at "<<edge<<" "<<fresh.info.path<<" ";
                return 1;
            }
        }
    }
    std::cout<<"OK\n";
}catch(const std::exception& e){
    std::cerr<<e.what()<<"\n";
    return 2;
}
