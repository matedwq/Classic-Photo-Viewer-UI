#include "asset_pack.hpp"
#include <algorithm>
#include <iostream>
#include <random>
#include <stdexcept>
using namespace cpv::pack;
void check(bool v){if(!v)throw std::runtime_error("asset pack assertion");}
void roundtrip(const Bytes& b){
    check(decode(Method::raw,b,b.size())==b);
    check(decode(Method::rle,encode_rle(b),b.size())==b);
    check(decode(Method::huffman,encode_huffman(b),b.size())==b);
    for(unsigned d:{16u,128u,512u}){
        auto lz=encode_lzss(b,d);check(decode(Method::lzss,lz,b.size())==b);
        check(decode(Method::lzss_huffman,wrap_lzss_huffman(lz),b.size())==b);
    }
}
template<class F>void rejects(F f){try{f();}catch(const std::runtime_error&){return;}throw std::runtime_error("malformed input accepted");}
int main(){try{
    roundtrip({});roundtrip({0});roundtrip({1,2});roundtrip(Bytes(10000,255));
    std::mt19937 rng(12345);
    for(std::size_t n:{3u,127u,128u,129u,130u,131u,257u,258u,259u,65535u,65536u,70000u}){
        Bytes b(n);for(auto& v:b)v=static_cast<std::uint8_t>(rng());roundtrip(b);
        for(std::size_t i=0;i<n;++i)b[i]=static_cast<std::uint8_t>(i%17);roundtrip(b);
    }
    Bytes b(140000);for(auto& v:b)v=static_cast<std::uint8_t>(rng());
    std::copy_n(b.begin(),4096,b.begin()+65535);roundtrip(b);
    rejects([]{decode(Method::raw,Bytes{1},0);});
    rejects([]{decode(Method::rle,Bytes{128},3);});
    rejects([]{decode(Method::rle,Bytes{2,1},3);});
    rejects([]{decode(Method::rle,Bytes{128,1},2);});
    rejects([]{decode(Method::lzss,Bytes{1,0,0,0},3);});
    rejects([]{decode(Method::lzss,Bytes{1,1,0,0},3);});
    rejects([]{decode(Method::lzss,Bytes{0},1);});
    rejects([]{decode(Method::lzss,Bytes{2,42},1);});
    rejects([]{decode(Method::lzss,Bytes{0,1,2},1);});
    rejects([]{decode(Method::raw,{},limit+1);});
    rejects([]{decode(static_cast<Method>(255),{},0);});
    rejects([]{decode(Method::huffman,Bytes{0,1,42,1,42},2);});
    rejects([]{decode(Method::huffman,Bytes{0,1,42},1);});
    rejects([]{decode(Method::huffman,Bytes{1,42,0},1);});
    rejects([]{decode(Method::huffman,Bytes{0,1,42,1,43,1},1);});
    rejects([]{decode(Method::huffman,Bytes{0,1,42,1,43},1);});
    rejects([]{decode(Method::lzss_huffman,Bytes{255,255,255,255},1);});
    rejects([]{decode(Method::lzss_huffman,Bytes{1,0,0},1);});
    std::cout<<"Asset pack raw/RLE/LZSS/Huffman roundtrips and malformed bounds PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}}
