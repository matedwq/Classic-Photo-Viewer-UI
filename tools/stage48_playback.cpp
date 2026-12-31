#include "apng_playback.hpp"
#include "decode_policy.hpp"
#include "gif_playback.hpp"
#include "webp_playback.hpp"
#include <array>
#include <cstdio>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
#include <iostream>
#include <stdexcept>

// Compare every presented BGRA byte (including RGB under transparent
// pixels), delays and the first loop boundary. Keep the two policies
// independent, including the work performed by advance().
namespace {
using namespace cpv;
template<class Factory> void verify(Factory create){
    auto a=create();
    auto b=[&]{ScopedDecodePolicy serial({true,true});return create();}();
    auto check=[&]{
        const auto& x=a.image();const auto& y=b.image();
        if(!x.width||!x.height||x.width!=y.width||x.height!=y.height||
            x.pixels!=y.pixels||x.pixels.size()!=4ull*x.width*x.height||
            a.index()!=b.index()||a.delay_ms()!=b.delay_ms()||
            a.completed_plays()!=b.completed_plays()||a.finished()!=b.finished())
            throw std::logic_error("frame mismatch");
    };
    for(unsigned frames=1;frames<=4096;++frames){
        check();
        if constexpr(requires{a.presentation_ns();})
            if(a.presentation_ns()!=b.presentation_ns())throw std::logic_error("timing mismatch");
        auto moved=a.advance();
        ScopedDecodePolicy serial({true,true});
        if(moved!=b.advance())throw std::logic_error("advance mismatch");
        if(!moved||a.completed_plays()){
            check();
            std::cout<<frames<<' '<<a.completed_plays()<<' '<<moved<<'\n';
            return;
        }
    }
    throw std::logic_error("loop limit");
}
}
int main()try{
    std::vector<std::uint8_t> bytes;
    std::array<std::uint8_t,8192> part;
#ifdef _WIN32
    _setmode(_fileno(stdin),_O_BINARY);
#endif
    while(auto n=std::fread(part.data(),1,part.size(),stdin)){
        if(bytes.size()+n>128u*1024*1024)return 2;
        bytes.insert(bytes.end(),part.begin(),part.begin()+n);
    }
    if(bytes.empty()||std::ferror(stdin))return 2;
    if(bytes[0]=='G')verify([&]{bool partial=false;return decode_policy.scalar?GifPlayback(decode_gif(bytes)):GifPlayback(prepare_gif_viewer(bytes,partial));});
    else if(bytes[0]==137)verify([&]{
        bool recovered=false;
        auto png=decode_policy.scalar?decode_apng_for_display(bytes,recovered):prepare_apng_viewer(bytes,recovered);
        return ApngPlayback(std::move(png));
    });
    else verify([&]{return WebpPlayback(decode_policy.scalar?prepare_webp_playback(bytes):prepare_webp_viewer(std::vector<std::uint8_t>(bytes)));});
    return 0;
}catch(const std::logic_error& e){
    std::cerr<<e.what()<<'\n';return 3;
}catch(const std::exception& e){
    std::cerr<<e.what()<<'\n';return 1;
}
