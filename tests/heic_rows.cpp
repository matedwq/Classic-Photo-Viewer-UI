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
    // Attach a synthetic 3 x 4 monochrome enhancement to the genuine IDR.
    // A correctly projected SDR image must match every original BGRA byte.
    auto projected=h;
    auto data=b;
    HeifItem gain;gain.id=2;gain.located=true;gain.type=fourcc('g','r','i','d');
    gain.total_size=8;gain.extents={{data.size(),8}};
    data.insert(data.end(),{0,0,3,2,0,192,0,128});
    projected.graph.items.items.push_back(gain);
    HevcConfig mono;mono.chroma_format=0;mono.luma_depth=8;
    auto property=[&](unsigned item,HeifValue value){
        projected.values.push_back(value);
        projected.graph.properties.emplace_back();
        projected.graph.associations.push_back({item,static_cast<std::uint16_t>(projected.values.size()),true});
    };
    property(2,HeifSpatial{192,128});
    property(2,HeifAux{"urn:com:apple:photo:2020:aux:hdrgainmap",{}});
    projected.graph.references.push_back({fourcc('a','u','x','l'),2,{id}});
    projected.graph.references.push_back({fourcc('d','i','m','g'),2,{}});
    for(unsigned n=3;n<15;++n){
        HeifItem t;t.id=n;t.located=true;t.type=fourcc('h','v','c','1');
        t.total_size=1;t.extents={{data.size(),1}};data.push_back(0);
        projected.graph.items.items.push_back(t);
        projected.graph.references.back().to.push_back(n);
        property(n,HeifSpatial{64,32});property(n,mono);
    }
    auto sdr=decode_heif_image(data,projected,id);
    check(sdr.width==display.width&&sdr.height==display.height&&sdr.pixels==display.pixels,
          "Apple gain grid changed SDR image");
    check(projected.graph.references.size()==2,"Input graph modified");
    // Reuse the IDR in a 3x3 grid with clipped, odd right and bottom
    // edges. All workers must produce the same cross-tile chroma and BGRA.
    auto grid=h;
    auto input=b;
    HeifItem master;master.id=2;master.type=fourcc('g','r','i','d');master.located=true;
    master.total_size=8;master.extents={{input.size(),8}};
    input.insert(input.end(),{0,0,2,2,4,127,2,255});
    grid.graph.items.items.push_back(master);
    grid.graph.items.primary_id=2;
    grid.graph.references.push_back({fourcc('d','i','m','g'),2,std::vector<std::uint32_t>(9,id)});
    grid.values.push_back(HeifSpatial{1151,767});
    grid.graph.properties.emplace_back();
    grid.graph.associations.push_back({2,static_cast<std::uint16_t>(grid.values.size()),true});
    const auto serial=decode_heif_image(input,grid,2,1);
    check(serial.width==1151&&serial.height==767,"Clipped grid dimensions");
    for(auto workers:{2u,6u})
        check(decode_heif_image(input,grid,2,workers).pixels==serial.pixels,"Parallel grid mismatch");
    // A late bad tile must fail the whole request and join all helpers.
    auto broken=*grid.graph.items.find(id);
    broken.id=3;broken.total_size=1;broken.extents={{input.size()-1,1}};
    grid.graph.items.items.push_back(broken);
    for(auto a:h.graph.associations){a.item_id=3;grid.graph.associations.push_back(a);}
    grid.graph.references.back().to.back()=3;
    bool failed=false;
    try{(void)decode_heif_image(input,grid,2,6);}catch(const std::runtime_error&){failed=true;}
    check(failed,"Broken parallel tile accepted");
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
             <<" depth="<<im.bit_depth<<" exact YUV, display, Apple gain grid and thumbnail PASS\n";
}
}
int main(int argc,char** argv){
    try{
        if(argc!=2)return 2;
        for(unsigned i=0;i<4;++i)compare(argv[1],i);
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
