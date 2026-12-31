#include "benchmark_encode.hpp"
#include "gif_playback.hpp"
#include "gif_palette.hpp"
#include "heif_parallel.hpp"
#include <atomic>
#include <iostream>
#include <stdexcept>

namespace {
using namespace cpv;
void check(bool ok){if(!ok)throw std::runtime_error("GIF regression");}

void alpha(){
    // Vary alignment and cover every byte of the vector and scalar tails.
    for(unsigned shift=0;shift<16;++shift)for(unsigned n=1;n<=130;++n){
        std::vector<std::uint8_t> bytes(4*n+shift,255);
        auto s=std::span(bytes).subspan(shift);
        for(unsigned i=0;i<n;++i)s[4*i]=std::uint8_t(i);
        check(gif_detail::opaque(s));
        for(unsigned k=3;k<s.size();k+=4){
            s[k]=std::uint8_t(k%255);
            check(!gif_detail::opaque(s));
            s[k]=255;
        }
    }
    // A hand-built frame cannot bypass validation with an absent transparent index.
    Gif g;g.width=128;g.height=1;g.frames.resize(1);
    g.frames[0].image={128,1,std::vector<std::uint8_t>(512,255)};
    g.frames[0].image.pixels[39]=254;
    bool rejected=false;
    try{GifPlayback bad(std::move(g));}catch(const std::runtime_error&){rejected=true;}
    check(rejected);
}

void compare(std::vector<std::uint8_t> b,bool damaged,bool serial){
    bool partial=false;
    ScopedDecodePolicy mode({serial,false});
    auto movie=prepare_gif_viewer(b,partial);
    check(partial==damaged&&!movie.frames().empty());
    GifPlayback fast(std::move(movie));
    ScopedDecodePolicy reference({true,true});
    bool recovered=false;
    GifPlayback scalar(decode_gif_for_display(b,recovered));
    check(recovered==damaged);
    for(unsigned i=0;i<25;++i){
        check(fast.image().pixels==scalar.image().pixels&&fast.index()==scalar.index()&&
              fast.delay_ms()==scalar.delay_ms()&&fast.completed_plays()==scalar.completed_plays());
        const bool moved=scalar.advance();
        ScopedDecodePolicy automatic({serial,false});
        check(fast.advance()==moved&&fast.finished()==scalar.finished());
        if(!moved){check(damaged);break;}
    }
}

void lanes(){
    std::array<std::atomic<unsigned>,6> active{};
    std::array<std::atomic<unsigned>,73> calls{};
    for(bool serial:{true,false}){
        ScopedDecodePolicy policy({serial,false});
        heif_parallel_for<true>(0,calls.size(),6,[&](std::size_t i,unsigned lane){
            check(lane<active.size()&&(!serial||lane==0));
            check(!active[lane].fetch_add(1));
            ++calls[i];
            check(active[lane].fetch_sub(1)==1);
        });
    }
    for(auto& n:calls)check(n==2);
}
}
int main()try{
    alpha();lanes();
    auto input=cpv::bench::encode::make(13);
    compare(input,false,false);
    compare(input,false,true);
    // Change the first frame's control and rotate the disposal policy.
    // Identical row counts exercise worker storage reuse and interlace.
    std::size_t offset=800;
    for(unsigned i=0;i<12;++i){
        check(input.at(offset)==33&&input.at(offset+1)==249);
        input[offset+3]=std::uint8_t(((i%4)<<2)|1);
        input[offset+6]=std::uint8_t(i==0?6:1);
        if(i%3==1)input[offset+17]|=64;
        offset+=19;
        while(input.at(offset))offset+=1+input.at(offset);
        ++offset;
    }
    compare(input,false,true);
    compare(input,false,false);
    input.resize(input.size()-32);
    compare(input,true,false);
    std::cout<<"GIF playback, SIMD tails, recovery and worker storage passed\n";
}catch(const std::exception& e){
    std::cerr<<e.what()<<'\n';return 1;
}
