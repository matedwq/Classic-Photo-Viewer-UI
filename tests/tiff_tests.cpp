#include "tiff.hpp"
#include <iostream>
#include <stdexcept>
using Bytes=std::vector<std::uint8_t>;
void require(bool ok,const char* msg){if(!ok)throw std::runtime_error(msg);}
Bytes fixture(bool little,unsigned photo){
    Bytes b{static_cast<std::uint8_t>(little?'I':'M'),static_cast<std::uint8_t>(little?'I':'M')};
    auto put=[&](unsigned v,unsigned n){for(unsigned i=0;i<n;++i)b.push_back(static_cast<std::uint8_t>(v>>(8*(little?i:n-1-i))));};
    put(42,2);put(8,4);put(9,2);
    auto field=[&](unsigned tag,unsigned type,unsigned val){
        put(tag,2);put(type,2);put(1,4);put(val,type==3?2:4);if(type==3)put(0,2);
    };
    field(256,3,2);field(257,3,1);field(258,3,8);field(259,3,1);field(262,3,photo);
    field(273,4,122);field(277,3,1);field(278,4,1);field(279,4,2);
    put(0,4);require(b.size()==122,"fixture offset");b.insert(b.end(),{17,205});return b;
}
int main(){try{
    unsigned good=0,bad=0;
    for(bool little:{false,true})for(unsigned photo:{0u,1u}){
        auto b=fixture(little,photo);auto im=cpv::decode_tiff(b);
        auto a=static_cast<std::uint8_t>(photo?17:238),c=static_cast<std::uint8_t>(photo?205:50);
        require(im.width==2&&im.height==1&&im.pixels==Bytes{a,a,a,255,c,c,c,255},"gray TIFF exact");++good;
        for(std::size_t n=0;n<b.size();++n){
            bool rejected=false;try{(void)cpv::decode_tiff(std::span(b).first(n));}catch(const std::runtime_error&){rejected=true;}
            require(rejected,"truncated TIFF accepted");++bad;
        }
    }
    std::cout<<"Classic TIFF grayscale: "<<good<<"/4 exact; "<<bad<<" truncated prefixes rejected PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
