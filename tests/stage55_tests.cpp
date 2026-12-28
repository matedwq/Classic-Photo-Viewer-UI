#include "animation_rows.hpp"
#include "apng_playback.hpp"
#include "benchmark_encode.hpp"
#include "decode_policy.hpp"
#include "gif_palette.hpp"
#include "webp_playback.hpp"
#include <array>
#include <iostream>
#include <stdexcept>
namespace {
using namespace cpv;
void check(bool condition,const char* description){
    if(!condition)throw std::logic_error(description);
}
void rows(){
    Image expected{512,768,std::vector<std::uint8_t>(512*768*4)};
    const auto stride=expected.width*4;
    for(unsigned n:{1,2,11,512}){
        for(unsigned y=0;y<expected.height;++y)
            for(unsigned x=0;x<stride;++x)
                expected.pixels[stride*y+x]=std::uint8_t(x*29+y/n);
        // Include differences in non-leading bytes of an otherwise flat row.
        expected.pixels[stride*251-1]^=1;
        expected.pixels[stride*720+3]=0;
        AnimationRows packed;
        auto copy=expected;
        if(packed.pack(copy)){
            check(packed.matches(copy)&&packed.storage()<expected.pixels.size(),"run storage");
            packed.expand(copy);
        }else check(n<11,"missed repetitions");
        check(copy.pixels==expected.pixels,"packed rows");
        AnimationRows incremental;
        auto decoded=incremental.collect(expected.width,expected.height,[&](auto emit){
            for(unsigned y=0;y<expected.height;++y)
                emit(std::span(expected.pixels).subspan(stride*y,stride));
        });
        if(incremental.matches(decoded))incremental.expand(decoded);
        check(decoded.pixels==expected.pixels,"row sink");
    }
    bool rejected=false;
    try{AnimationRows{}.collect(32,64,[](auto emit){emit(std::array<std::uint8_t,127>{});});}
    catch(const std::runtime_error&){rejected=true;}
    check(rejected,"invalid row length");
}
void palette(){
    std::array<gif_detail::Colour,256> colours;
    for(unsigned i=0;i<256;++i)colours[i]={std::uint8_t(i),42,1,std::uint8_t(i%2?0:255)};
    for(auto cols:{16u,256u})for(auto width:{127u,128u,253u,800u}){
        std::vector<std::uint8_t> ids(width*24+23);
        for(unsigned i=0;i<ids.size();++i)ids[i]=std::uint8_t((i%width+i/width/3)%cols);
        ids[4*width-1]^=1;
        std::vector<std::uint8_t> pixels(ids.size()*4);
        gif_detail::expand_rows(ids.data(),pixels.data(),ids.size(),width,std::span(colours).first(cols));
        for(unsigned i=0;i<ids.size();++i)
            check(!std::memcmp(pixels.data()+4*i,&colours[ids[i]],4),"indexed output");
    }
}
template<class T,class Plain> void compare(T compact,Plain plain){
    std::size_t size=0,count=0,raw=0;
    for(auto& f:compact.frames){
        size+=f.rows.storage()+f.image.pixels.size();
        count+=f.rows.matches(f.image);
    }
    for(auto& f:plain.frames)raw+=f.image.pixels.size();
    check(count>0&&size*2<raw,"frame compaction");
    std::cout<<"retained "<<raw<<" "<<size<<" "<<count<<"\n";
    using Player=std::conditional_t<std::is_same_v<T,Apng>,ApngPlayback,WebpPlayback>;
    Player player(std::move(compact)),baseline(std::move(plain));
    for(unsigned i=0;i<25;++i){
        check(player.image().pixels==baseline.image().pixels,"decoded pixels");
        check(player.index()==baseline.index()&&player.completed_plays()==baseline.completed_plays()&&
              player.presentation_ns()==baseline.presentation_ns(),"timeline");
        check(player.advance()&&baseline.advance(),"loop");
    }
}
void motion(){
    auto input=bench::encode::make(14);
    auto ref=[&]{ScopedDecodePolicy single({true,true});return decode_webp_animation(input);}();
    compare(prepare_webp_viewer(std::move(input)),std::move(ref));
    input=bench::encode::make(15);
    auto plain=[&]{ScopedDecodePolicy single({true,true});return decode_apng(input);}();
    bool recovered=false;
    compare(prepare_apng_viewer(input,recovered),std::move(plain));
    check(!recovered,"valid APNG");
}
}
int main()try{rows();palette();motion();}
catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
