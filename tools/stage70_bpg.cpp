// External BPG stream on stdin. Only change the reference marker on
// the last predicted picture in each layer. Compare independent random
// seeks with the sequential raster and emit the original timing and CRCs.
#include "scene.hpp"
#include "png.hpp"
#include <array>
#include <iostream>
#include <iterator>
#include <stdexcept>

int main()try{
    using namespace cpv;
    std::vector<std::uint8_t> bytes(std::istreambuf_iterator<char>(std::cin),{});
    if(bytes.size()<8||bytes.size()>(16u<<20))return 1;
    std::array<size_t,2> final{};
    for(size_t i=3;i+2<bytes.size();++i)
        if(bytes[i-3]==0&&bytes[i-2]==0&&bytes[i-1]==1&&bytes[i]==2&&
           (bytes[i+1]>>3)<2&&(bytes[i+2]&128))final[bytes[i+1]>>3]=i;
    if(!final[0])return 2;
    std::vector<unsigned> crc;
    std::vector<std::uint64_t> times;
    for(unsigned variant=0;variant<2;++variant){
        if(variant)for(auto offset:final)if(offset)bytes[offset]=0;
        auto film=parse_scene(bytes);
        if(film.preview||film.frames<2||film.durationNS.size()!=film.frames)return 3;
        if(!variant)times=film.durationNS;
        else if(times!=film.durationNS)return 4;
        for(unsigned i=0;i<film.frames;++i){
            auto n=image_crc32(film.draw(i,0).pixels);
            if(!variant)crc.push_back(n);
            if(n!=crc.at(i))return 5;
        }
        for(auto i:{film.frames/2,0u,film.frames-1,1u,film.frames-1})
            if(image_crc32(film.draw(i,0).pixels)!=crc.at(i))return 6;
    }
    for(size_t i=0;i<crc.size();++i)std::cout<<times[i]<<' '<<crc[i]<<'\n';
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 7;}
