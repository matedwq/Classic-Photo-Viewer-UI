// Read one image from stdin and compare automatic and single-thread scalar
// display and thumbnail pixels. Exit 1 means that both policies rejected
// at least one request. Exit 2 indicates a test error or a mismatch.
#include "decode_policy.hpp"
#include "image_decode.hpp"
#include "thumbnail_decode.hpp"
#include <algorithm>
#include <array>
#include <cstdio>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <vector>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

namespace {
using namespace cpv;
template<class F> bool compare(F decode) {
    auto render=[&](bool scalar) {
        ScopedDecodePolicy policy({scalar,scalar});
        using Surface=decltype(decode());
        std::optional<Surface> image;
        try { image.emplace(decode()); }
        catch(const std::runtime_error&) {}
        return image;
    };
    auto a=render(false), b=render(true);
    if(!a&&!b) {std::cout<<" -";return false;}
    if(!a||!b||!a->width||!a->height||a->width!=b->width||a->height!=b->height||
       a->pixels!=b->pixels||a->pixels.size()!=4ull*a->width*a->height)
        throw std::logic_error("pixel mismatch");
    std::cout<<' '<<a->width<<'x'<<a->height;
    return true;
}
}

int main() try {
#ifdef _WIN32
    _setmode(_fileno(stdin),_O_BINARY);
#endif
    std::vector<std::uint8_t> bytes;
    std::array<std::uint8_t,8192> block;
    while(auto n=std::fread(block.data(),1,block.size(),stdin)){
        if(bytes.size()+n>(128u<<20))return 2;
        bytes.insert(bytes.end(),block.begin(),block.begin()+n);
    }
    if(std::ferror(stdin)||bytes.empty())return 2;
    bool ok=compare([&]{return cpv::decode_image(bytes);});
    for(auto edge:{96u,128u,256u,512u,1024u})
        ok&=compare([&]{return cpv::decode_thumbnail(bytes,edge).bitmap;});
    std::cout<<'\n';
    return ok?0:1;
}catch(const std::exception& e){
    std::cerr<<e.what()<<'\n';
    return 2;
}
