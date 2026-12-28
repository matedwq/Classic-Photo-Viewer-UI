// Compare frames through the third loop, including the transition from
// per-frame expansion to reuse. Preserve finite repeat counts in the input.
#include "decode_policy.hpp"
#include "gif_playback.hpp"
#include <array>
#include <cstdio>
#include <iostream>
#include <stdexcept>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

int main() try {
    using namespace cpv;
#ifdef _WIN32
    _setmode(_fileno(stdin),_O_BINARY);
#endif
    std::array<std::uint8_t,8192> block;
    std::vector<std::uint8_t> bytes;
    while(auto n=std::fread(block.data(),1,block.size(),stdin)){
        if(bytes.size()+n>(128u<<20))return 2;
        bytes.insert(bytes.end(),block.begin(),block.begin()+n);
    }
    if(std::ferror(stdin)||bytes.empty())return 2;
    GifPlayback automatic(decode_gif(bytes));
    auto scalar=[&]{
        ScopedDecodePolicy policy({true,true});
        return GifPlayback(decode_gif(bytes));
    }();
    std::shared_ptr<const Image> sample;
    std::size_t index=0;
    bool reused=false;
    for(unsigned frames=1;frames<=3*4096;++frames){
        const auto& a=automatic.image();
        const auto& b=scalar.image();
        if(!a.width||!a.height||a.width!=b.width||a.height!=b.height||
           a.pixels!=b.pixels||automatic.index()!=scalar.index()||
           automatic.delay_ms()!=scalar.delay_ms()||automatic.finished()!=scalar.finished()||
           automatic.completed_plays()!=scalar.completed_plays())
            throw std::logic_error("presentation mismatch");
        if(auto surface=automatic.indexed_surface()){
            if(automatic.completed_plays()==1&&!sample){
                sample=surface;
                index=automatic.index();
            }else if(automatic.completed_plays()==2&&index==automatic.index()){
                reused=surface==sample;
            }
        }
        bool moved=automatic.advance();
        ScopedDecodePolicy policy({true,true});
        if(moved!=scalar.advance()||automatic.finished()!=scalar.finished()||
           automatic.completed_plays()!=scalar.completed_plays())
            throw std::logic_error("loop mismatch");
        if(!moved||automatic.completed_plays()==3){
            std::cout<<frames<<' '<<automatic.completed_plays()<<' '<<reused<<'\n';
            return 0;
        }
    }
    throw std::logic_error("cycle limit");
}catch(const std::exception& e){
    std::cerr<<e.what()<<'\n';
    return 1;
}
