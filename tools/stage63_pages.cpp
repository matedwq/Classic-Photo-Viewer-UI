// Qualification only. Compare an indexed document with a fresh reader
// when stepping forward, backward and across dictionary boundaries.
#include "scene.hpp"
#include "viewport.hpp"
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <set>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
int main()try{
    using namespace cpv;
#ifdef _WIN32
    _setmode(_fileno(stdin),_O_BINARY);
#endif
    std::vector<std::uint8_t> bytes{std::istreambuf_iterator<char>(std::cin),{}};
    if(bytes.empty()||bytes.size()>(128u<<20))return 2;
    auto scene=parse_scene(bytes);
    if(scene.pages<2){std::cout<<"single\n";return 0;}
    auto sample=[](const Scene& book,unsigned page){
        try{return book.draw(page,384);}
        catch(const std::runtime_error&){return Image{};}
    };
    unsigned success=0,missing=0;
    std::set<unsigned> unique;
    for(auto page:{0u,1u,0u,scene.pages/2,scene.pages-1,1u,0u}){
        auto reused=sample(scene,page);
        auto fresh=sample(parse_scene(bytes),page);
        if(fresh.width!=reused.width||fresh.height!=reused.height||fresh.pixels!=reused.pixels)
            throw std::runtime_error("Content differs on page revisit");
        if(fresh.pixels.empty())++missing;
        else{++success;unique.insert(page);}
    }
    std::cout<<scene.pages<<' '<<success<<' '<<missing<<' '<<unique.size()<<'\n';
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
