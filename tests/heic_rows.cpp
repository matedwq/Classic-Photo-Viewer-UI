#include "heif_alpha.hpp"
#include "hevc_substreams.hpp"
#include "thumbnail_decode.hpp"
#include "image_decode.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
using namespace cpv;
namespace {
void check(bool ok,const char* reason){if(!ok)throw std::runtime_error(reason);}
void compare(const std::filesystem::path& root,unsigned index){
    const auto name=std::to_string(index);
    std::ifstream f(root/(name+".heic"),std::ios::binary),ref(root/(name+".yuv"),std::ios::binary);
    check(f&&ref,"Missing inputs");
    std::vector<std::uint8_t> b{std::istreambuf_iterator<char>(f),{}};
    auto h=parse_heif_typed(b);
    auto id=h.graph.items.primary_id;
    auto p=select_heif_direct(h,id);
    auto pic=parse_hevc_picture(b,*h.graph.items.find(id),*p.config);
    check(pic.slices.size()==1&&pic.pps.wpp==(index!=1)&&pic.sps.core.scaling_enabled==(index!=0),"Encoder flags");
    check(pic.slices[0].header.entry_sizes_ebsp.size()==(index==1?0:7),"Row entry points");
    auto im=reconstruct_hevc_visible(pic);
    check(im.bit_depth==(index==3?10u:8u),"Depth");
    for(const auto& plane:im.planes)for(auto v:plane.samples){
        int x=ref.get();
        if(im.bit_depth==10)x+=256*ref.get();
        check(x==int(v),"YUV mismatch");
    }
    check(ref.peek()==EOF,"Reference length");
    auto display=decode_image(b);
    check(display.width==384&&display.height==256,"Display");
    auto thumb=decode_thumbnail(b,96);
    check(thumb.bitmap.width==96&&thumb.bitmap.height==64,"Thumbnail");
    if(pic.pps.wpp){
        auto bad=pic;
        bad.slices.front().header.entry_sizes_ebsp.pop_back();
        check(!inspect_hevc_scope(bad).initial_candidate(),"Missing entry accepted");
        bad=pic;bad.slices.front().header.entry_sizes_ebsp.front()=1;
        bool rejected=false;
        try{(void)reconstruct_hevc_visible(bad);}catch(const std::runtime_error&){rejected=true;}
        check(rejected,"Bad WPP size accepted");
    }
    std::cout<<"HEVC case "<<index<<" WPP="<<pic.pps.wpp<<" scaling="<<pic.sps.core.scaling_enabled
             <<" depth="<<im.bit_depth<<" exact YUV, display and thumbnail PASS\n";
}
}
int main(int argc,char** argv){
    try{
        if(argc!=2)return 2;
        for(unsigned i=0;i<4;++i)compare(argv[1],i);
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
