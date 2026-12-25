// Link the 1.2.4 implementation in a separate namespace. Only the test
// driver crosses the boundary, using C++ spans over the same source bytes.
#include "gif_playback.hpp"
#include <algorithm>
#include <chrono>
#include <fstream>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>

namespace replay {
using Bytes=std::span<const std::uint8_t>;
using Player=cpv::GifPlayback;
struct Stream {
    virtual ~Stream()=default;
    virtual bool advance()=0;
    virtual Bytes frame() const=0;
    virtual std::array<std::size_t,8> state() const=0;
    std::size_t count{};
    bool partial{};
};
using Factory=std::unique_ptr<Stream>(Bytes);
Factory old_version,new_version;
namespace {
struct Sequence final:Stream {
    std::unique_ptr<Player> playback;
    explicit Sequence(Bytes bytes){
        auto movie=cpv::decode_gif_for_display(bytes,partial);
        count=movie.frames.size();
        playback=std::make_unique<Player>(std::move(movie));
    }
    bool advance() override{return playback->advance();}
    Bytes frame() const override{return playback->image().pixels;}
    std::array<std::size_t,8> state() const override{
        const auto& p=*playback;
        return {count,std::size_t(partial),p.image().width,p.image().height,p.index(),
                p.delay_ms(),p.completed_plays(),std::size_t(p.finished())};
    }
};
}
#ifdef CPV_REFERENCE
std::unique_ptr<Stream> old_version(Bytes bytes){return std::make_unique<Sequence>(bytes);}
#else
std::unique_ptr<Stream> new_version(Bytes bytes){return std::make_unique<Sequence>(bytes);}
void check(bool ok){if(!ok)throw std::runtime_error("GIF comparison failed");}
double timed(Factory& open,Bytes bytes){
    using Clock=std::chrono::steady_clock;
    const auto start=Clock::now();
    auto movie=open(bytes);
    for(std::size_t i=1;i<movie->count;++i)check(movie->advance());
    const auto end=Clock::now();
    check(!movie->frame().empty());
    return std::chrono::duration<double,std::milli>(end-start).count();
}
void test(std::string hash,unsigned order){
    std::ifstream f("gifs/"+hash,std::ios::binary|std::ios::ate);
    check(f&&f.tellg()>0&&f.tellg()<=64*1024*1024);
    std::vector<std::uint8_t> input(static_cast<std::size_t>(f.tellg()));
    f.seekg(0);check(bool(f.read(reinterpret_cast<char*>(input.data()),input.size())));
    // The compatibility manifest also contains malformed inputs that
    // deliberately exercise the decoder's rejection path.
    std::unique_ptr<Stream> a,b;
    std::string oldError,newError;
    try{a=old_version(input);}catch(const std::runtime_error& e){oldError=e.what();}
    try{b=new_version(input);}catch(const std::runtime_error& e){newError=e.what();}
    if(!a||!b){
        check(!a&&!b&&!oldError.empty()&&oldError==newError);
        std::cout<<hash<<" 0 0 0 0 REJECT"<<std::endl;
        return;
    }
    const auto count=a->count;
    const bool partial=a->partial;
    for(std::size_t i=0;i<=count;++i){
        if(i)check(a->advance()==b->advance());
        check(a->state()==b->state());
        check(std::ranges::equal(a->frame(),b->frame()));
    }
    a.reset();b.reset();
    double t[2][6]{};
    for(unsigned i=0;i<6;++i){
        unsigned first=(order+i)%2;
        for(unsigned j:{first,1u-first})t[j][i]=timed(j?new_version:old_version,input);
    }
    std::cout<<hash<<" "<<count<<" "<<partial;
    for(auto& v:t){
        std::sort(v,v+6);
        std::cout<<" "<<(v[2]+v[3])/2;
    }
    std::cout<<" PASS"<<std::endl;
}
#endif
}
#ifndef CPV_REFERENCE
int main(){
    std::string hash;
    unsigned i=0;
    while(std::cin>>hash)replay::test(hash,i++);
    return i?0:1;
}
#endif
