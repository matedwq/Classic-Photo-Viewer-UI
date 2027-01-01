#include "decode_policy.hpp"
#include "format_registry.hpp"
#include "jpeg_idct.hpp"
#include "thumbnail_decode.hpp"
#include "thumbnail_test_fixtures.hpp"
#include <algorithm>
#include <iostream>
#include <stdexcept>
using namespace cpv;
namespace {
void check(bool ok){if(!ok)throw std::runtime_error("Stage 86 mismatch");}
struct Stream final:ThumbnailInputStream{
    std::vector<std::uint8_t> bytes;
    std::size_t pos=0,advertised=0;
    bool length(std::uint64_t& n)override{n=advertised;return true;}
    bool seek(std::uint64_t n)override{
        if(n>bytes.size())return false;
        pos=std::size_t(n);
        return true;
    }
    void rewind()override{pos=0;}
    ThumbnailReadResult read(std::span<std::uint8_t> dst)override{
        const auto count=std::min({bytes.size()-pos,dst.size(),std::size_t(7919)});
        std::copy_n(bytes.data()+pos,count,dst.data());
        pos+=count;
        return {count,pos==bytes.size()};
    }
};
void snapshots(){
    Stream s;
    s.bytes=thumbnail_fixture::jpeg(1061,913);
    // Use valid COM segments so that the input exceeds the streaming threshold.
    thumbnail_fixture::Bytes padding;
    for(unsigned i=0;i<10;++i)thumbnail_fixture::marker(padding,254,thumbnail_fixture::Bytes(60000,43));
    s.bytes.insert(s.bytes.begin()+2,padding.begin(),padding.end());
    s.advertised=s.bytes.size();
    for(unsigned edge:{96,128,256,512,1024}){
        auto a=decode_thumbnail_stream(s,edge);
        auto b=decode_thumbnail(s.bytes,edge);
        check(a.bitmap.width==b.bitmap.width&&a.bitmap.height==b.bitmap.height&&
              a.bitmap.pixels==b.bitmap.pixels&&a.info.jpeg_denominator==b.info.jpeg_denominator);
    }
    auto fails=[&](ThumbnailCancellation cancel,ThumbnailFailure reason){
        try{decode_thumbnail_stream(s,256,{},cancel);}
        catch(const ThumbnailError& e){check(e.reason()==reason);return;}
        check(false);
    };
    ++s.advertised;fails({},ThumbnailFailure::stream);
    s.advertised-=2;fails({},ThumbnailFailure::stream);
    ++s.advertised;
    s.rewind();
    fails({[](void* p)noexcept{return static_cast<Stream*>(p)->pos>32000;},&s},ThumbnailFailure::cancelled);
    check(s.pos<65536);
}
void roundTrip(){
    using namespace cpv::jpeg_idct;
    std::uint32_t state=8073;
    for(unsigned i=0;i<16384;++i){
        Block b{};
        for(auto& value:b){
            state=state*1664525u+1013904223u;
            value=int(state>>24)-128;
        }
        if(i%3==0){
            b={};
            b[0]=int(i%192)*8-764;
            // Frequency four produces many samples at half-integer boundaries.
            b[4]=int(i%7)*8+8;
            b[32]=int(i%9)*8+8;
        }
        if(i%13==0)b[63]=4194304+int(i%3)-1;
        if(i%17==0)b[17]=-134215680;
        check(transform(b)==scalar(b));
    }
}
void suffixes(){
    for(const auto& item:registered_formats){
        std::string upper;
        for(auto c:item.extension)upper+=char(c>=L'a'&&c<=L'z'?c-32:c);
        check(registered_suffix(std::string_view(upper)));
    }
    for(std::string_view text:{".jp/","..png",".jpeg1",".\xff","", ".hevc"})
        check(!registered_suffix(text));
}
}
int main()try{
    snapshots();roundTrip();suffixes();
    std::cout<<"Stage 86 passed\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
