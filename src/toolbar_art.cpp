#include "toolbar_art.hpp"
#include <algorithm>
#include <stdexcept>
namespace cpv::toolbar {
Image frame(const Image& sheet,Sheet spec,State state){
    const auto n=static_cast<unsigned>(state);
    if(n>=4||!spec.width||!spec.height||spec.width>4096||spec.height>4096||
       sheet.width!=spec.width*4||sheet.height!=spec.height||
       sheet.pixels.size()!=std::size_t(sheet.width)*sheet.height*4)
        throw std::runtime_error("invalid toolbar sprite");
    Image out{spec.width,spec.height,std::vector<std::uint8_t>(std::size_t(spec.width)*spec.height*4)};
    for(std::size_t y=0;y<spec.height;++y){
        auto from=(y*sheet.width+n*spec.width)*4;
        std::copy_n(sheet.pixels.data()+from,std::size_t(spec.width)*4,out.pixels.data()+y*spec.width*4);
    }
    return out;
}
Image composite(const Image& source,std::uint8_t blue,std::uint8_t green,std::uint8_t red){
    if(source.pixels.size()%4)throw std::runtime_error("invalid BGRA pixels");
    Image out=source;const unsigned bg[]={blue,green,red};
    for(std::size_t i=0;i<out.pixels.size();i+=4){
        const unsigned alpha=out.pixels[i+3];
        for(unsigned c=0;c<3;++c)out.pixels[i+c]=static_cast<std::uint8_t>((unsigned(out.pixels[i+c])*alpha+bg[c]*(255-alpha)+127)/255);
        out.pixels[i+3]=255;
    }
    return out;
}
}
