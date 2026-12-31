// Supply original files. Compare each Quick Look request with a fresh
// seekable stream, both when reducing the edge and when increasing it.
#include "media.hpp"
#include <iostream>
int main(int argc,char** argv)try{
    using namespace cpv;
    ThumbnailLimits limits;
    limits.large_flat_stream=true;
    ThumbnailAdmission budget;
    for(int i=1;i<argc;++i){
        for(unsigned edge:{256,256,96,128,512,1024,192,64}){
            const auto cached=mac::thumbnail(argv[i],edge);
            mac::Stream fresh(argv[i]);
            const auto source=decode_thumbnail_stream(fresh,edge,limits,{},&budget);
            const auto& bitmap=source.bitmap;
            if(cached.width!=bitmap.width||cached.height!=bitmap.height||
               cached.has_alpha!=bitmap.has_alpha||cached.pixels!=bitmap.pixels){
                std::cerr<<"Mismatch at "<<edge<<" px, "<<source.info.path<<'\n';
                return 2;
            }
        }
    }
    std::cout<<"PASS "<<argc-1<<"\n";
    return argc>1?0:2;
}catch(const std::exception& e){
    std::cerr<<e.what()<<"\n";return 1;
}
