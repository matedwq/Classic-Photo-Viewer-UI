#include "webp_lossless.hpp"
#include <iostream>
#include <stdexcept>
using B=std::vector<std::uint8_t>;
struct Writer{
    B b{0x2f};unsigned pos=0;
    void bits(unsigned v,unsigned n){
        for(unsigned i=0;i<n;++i,++pos){if(pos%8==0)b.push_back(0);b.back()|=static_cast<std::uint8_t>(((v>>i)&1)<<(pos%8));}
    }
    void single(unsigned s){bits(1,1);bits(0,1);bits(s>1,1);bits(s,s>1?8:1);}
    void header(unsigned w,unsigned h){bits(w-1,14);bits(h-1,14);bits(1,1);bits(0,3);bits(0,1);bits(0,1);bits(0,1);}
};
void require(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
int main(){try{
    unsigned valid=0,invalid=0;
    auto reject=[&](const B& b){bool no=false;try{(void)cpv::decode_webp_lossless(b);}catch(const std::runtime_error&){no=true;}require(no,"invalid VP8L accepted");++invalid;};
    for(unsigned w:{1u,2u,17u,257u})for(unsigned h:{1u,7u})for(unsigned a:{0u,1u,128u,255u}){
        Writer f;f.header(w,h);f.single(9);f.single(71);f.single(19);f.single(a);f.single(0);
        auto im=cpv::decode_webp_lossless(f.b);
        require(im.width==w&&im.height==h&&im.pixels.size()==std::size_t(w)*h*4,"dimensions");
        for(std::size_t i=0;i<im.pixels.size();i+=4)require(im.pixels[i]==19&&im.pixels[i+1]==9&&im.pixels[i+2]==71&&im.pixels[i+3]==a,"constant pixel");
        ++valid;for(std::size_t n=0;n<f.b.size();++n)reject(B(f.b.begin(),f.b.begin()+n));
    }
    Writer f;f.header(1,1);f.single(7);f.single(1);f.single(2);f.single(255);f.single(0);
    auto bad=f.b;bad[4]|=0x20;reject(bad);bad=f.b;bad[5]|=1;reject(bad);bad=f.b;bad[5]|=4;reject(bad);
    bad=f.b;bad[5]=2;reject(bad); // enabled cache, invalid size 0
    std::cout<<"Native VP8L entropy: "<<valid<<" exact constants, "<<invalid<<" malformed/truncated/unsupported rejected PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
