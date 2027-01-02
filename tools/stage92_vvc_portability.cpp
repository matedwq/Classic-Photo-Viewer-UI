// Native VVC regression. Arguments: synthetic streams and the public HEIF file.
// Compare stdout to docs/stage92-vvc-display.csv. Nothing is bundled in CPV.
#include "checksums.hpp"
#include "decode_policy.hpp"
#include "heif_direct.hpp"
#include "image_decode.hpp"
#include "thumbnail_decode.hpp"
#include "vvc.hpp"
#include <algorithm>
#include <array>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
using namespace cpv;
using Bytes=std::vector<std::uint8_t>;
void require(bool v){
    if(!v)throw std::runtime_error("VVC image or control mismatch");
}
unsigned digit(char c){
    if(c>='0'&&c<='9')return unsigned(c-'0');
    require(c>='a'&&c<='f');
    return unsigned(c-'a'+10);
}
std::string digest(const Bytes& b){
    std::array<std::uint8_t,64> value{};
    require(sha2_bytes(b,256,value)==32);
    constexpr char hex[]="0123456789abcdef";
    std::string out;
    for(unsigned i=0;i<32;++i){
        out+=hex[value[i]>>4];
        out+=hex[value[i]&15];
    }
    return out;
}
std::uint64_t fingerprint(const Bytes& bytes){
    std::uint64_t h=0;
    for(auto v:bytes)h=h*131+v;
    return h;
}
void verify(const std::string& name,const Bytes& input){
    const auto pic=decode_vvc_intra(input,1u<<24);
    Bytes samples;
    for(const auto& p:pic.planes)for(auto v:p.samples){
        samples.push_back(std::uint8_t(v));
        samples.push_back(std::uint8_t(v>>8));
    }
    bool preview=true;
    const auto im=decode_for_viewer(input,preview);
    require(!preview&&im.width==pic.planes[0].width&&im.height==pic.planes[0].height);
    {
        ScopedDecodePolicy scalar({true,true});
        const auto other=decode_for_viewer(input,preview);
        require(!preview&&im.width==other.width&&im.height==other.height&&im.pixels==other.pixels);
    }
    std::cout<<name<<','<<digest(input)<<','<<digest(samples)<<','<<im.width<<','<<im.height
             <<','<<samples.size()/2<<','<<fingerprint(im.pixels);
    for(unsigned edge:{96,128,256,512,1024}){
        const auto thumb=decode_thumbnail(input,edge);
        ScopedDecodePolicy scalar({true,true});
        const auto other=decode_thumbnail(input,edge);
        const auto& a=thumb.bitmap;
        const auto& b=other.bitmap;
        require(thumb.info.path=="vvic-primary"&&other.info.path=="vvic-primary");
        require(a.width&&a.height&&a.width==b.width&&a.height==b.height&&a.pixels==b.pixels);
        require(std::max(a.width,a.height)==std::min(edge,std::max(im.width,im.height)));
        std::cout<<','<<fingerprint(a.pixels);
    }
    std::cout<<'\n';
}
}
int main(int argc,char** argv)try{
    if(argc!=3)return 2;
    std::ifstream fixture(argv[2],std::ios::binary);
    const Bytes real{std::istreambuf_iterator<char>(fixture),{}};
    require(real.size()==666);
    std::ifstream synthetic(argv[1]);
    std::cout<<"id,sha256_heif,sha256_planar_le16,width,height,plane_samples,view_hash,hash_96,hash_128,hash_256,hash_512,hash_1024\n";
    unsigned count=0;
    bool inserted=false;
    std::string name,text;
    while(synthetic>>name>>text){
        if(!inserted&&name>"public"){
            verify("public",real);
            inserted=true;
        }
        require(text.size()%2==0&&text.size()<=65536);
        Bytes b(text.size()/2);
        for(std::size_t i=0;i<b.size();++i)b[i]=std::uint8_t((digit(text[2*i])<<4)+digit(text[2*i+1]));
        verify(name,b);
        ++count;
    }
    require(count==845&&inserted);
}catch(const std::exception& e){
    std::cerr<<e.what()<<'\n';
    return 1;
}
