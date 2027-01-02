// Extra validation for generated VVC stills. For every example.heif supply
// example.ref, the concatenated visible planes as little-endian 16-bit samples.
// Link with the native thumbnail and codec libraries. Console output is CSV.
#include "decode_policy.hpp"
#include "heif_direct.hpp"
#include "image_decode.hpp"
#include "thumbnail_decode.hpp"
#include "vvc.hpp"
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <vector>

namespace {
using namespace cpv;
using Buffer=std::vector<std::uint8_t>;
using Clock=std::chrono::steady_clock;
void require(bool ok){
    if(!ok)throw std::runtime_error("Unexpected sample, geometry or thumbnail");
}
Buffer readFile(const std::filesystem::path& file){
    std::ifstream in(file,std::ios::binary);
    if(!in)throw std::runtime_error("Cannot open test input");
    return {std::istreambuf_iterator<char>(in),{}};
}
std::uint64_t checksum(const Buffer& bytes){
    std::uint64_t h=0;
    for(auto v:bytes)h=h*131+v;
    return h;
}
void verify(std::filesystem::path name){
    const auto input=readFile(name);
    const auto ref=readFile(name.replace_extension(".ref"));
    auto pic=decode_vvc_intra(input,1u<<24);
    std::size_t i=0;
    for(const auto& p:pic.planes)for(auto word:p.samples){
        require(i+1<ref.size()&&word==(ref[i]|(ref[i+1]<<8)));
        i+=2;
    }
    require(i&&i==ref.size());
    bool preview=true;
    auto start=Clock::now();
    auto image=decode_for_viewer(input,preview);
    auto elapsed=std::chrono::duration<double,std::milli>(Clock::now()-start).count();
    require(!preview&&image.width==pic.planes[0].width&&image.height==pic.planes[0].height);
    {
        ScopedDecodePolicy scalar({true,true});
        auto control=decode_for_viewer(input,preview);
        require(!preview&&image.width==control.width&&image.height==control.height&&image.pixels==control.pixels);
    }
    std::cout<<name.stem().string()<<','<<image.width<<','<<image.height<<','<<i/2<<','<<checksum(image.pixels)<<','<<elapsed;
    for(auto edge:{96,128,256,512,1024}){
        start=Clock::now();
        auto thumb=decode_thumbnail(input,edge);
        auto ms=std::chrono::duration<double,std::milli>(Clock::now()-start).count();
        ScopedDecodePolicy scalar({true,true});
        auto control=decode_thumbnail(input,edge);
        const auto& a=thumb.bitmap;
        const auto& b=control.bitmap;
        require(thumb.info.path=="vvic-primary"&&control.info.path=="vvic-primary");
        require(a.width&&a.height&&a.width==b.width&&a.height==b.height&&a.pixels==b.pixels);
        require(std::max(a.width,a.height)==std::min(unsigned(edge),std::max(image.width,image.height)));
        std::cout<<','<<checksum(a.pixels)<<','<<ms;
    }
    std::cout<<'\n';
}
}
int main(int argc,char** argv)try{
    if(argc<2)return 2;
    std::cout<<"id,width,height,plane_samples,view_hash,view_ms";
    for(auto edge:{96,128,256,512,1024})std::cout<<",hash_"<<edge<<",ms_"<<edge;
    std::cout<<'\n';
    for(int k=1;k<argc;++k)verify(argv[k]);
}catch(const std::exception& e){
    std::cerr<<e.what()<<'\n';
    return 1;
}
