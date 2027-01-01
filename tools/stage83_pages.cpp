// Offline navigation check. The document buffer remains alive during replay.
#include "scene.hpp"
#include <iostream>
#include <iterator>
#include <vector>

int main()try{
    using namespace cpv;
    std::cin.sync_with_stdio(false);
    std::vector<std::uint8_t> data{std::istreambuf_iterator<char>(std::cin),{}};
    auto scene=parse_scene(data);
    if(!scene.pages||!scene.draw||scene.pages>4096)return 2;
    auto draw=[&](unsigned page)->std::uint64_t{
        try{
            auto image=scene.draw(page,160);
            if(!image.width||!image.height||image.pixels.size()!=4ull*image.width*image.height)return 0;
            std::uint64_t h=(std::uint64_t(image.width)<<32)|image.height;
            for(auto v:image.pixels)h=h*131+v;
            return h?h:1;
        }catch(const std::runtime_error&){return 0;}
    };
    std::vector<std::uint64_t> seen(scene.pages);
    unsigned missing=0,moved=0;
    for(unsigned i=0;i<scene.pages;++i){
        seen[i]=draw(i);
        if(!seen[i])++missing;
    }
    if(scene.pages>1)for(auto i=scene.pages;i-->0;)if(draw(i)!=seen[i])++moved;
    std::cout<<scene.pages<<" "<<missing<<" "<<moved<<"\n";
    return moved?1:0;
}catch(const std::exception&){return 2;}
