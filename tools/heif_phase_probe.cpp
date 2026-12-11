// Test-only direct HEIC coarse phase timings, never linked into viewer.
#include "heif_direct.hpp"
#include "hevc_substreams.hpp"
#include "hevc_picture_sao.hpp"
#include <chrono>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <utility>
int main(int argc,char** argv){try{
    using namespace cpv;
    using Clock=std::chrono::steady_clock;
    auto ms=[](auto a,auto b){return std::chrono::duration<double,std::milli>(b-a).count();};
    if(argc!=2)throw std::runtime_error("usage: heif_phase_probe input");
    std::ifstream in(argv[1],std::ios::binary|std::ios::ate);
    if(!in)throw std::runtime_error("open");
    auto size=in.tellg();
    if(size<=0||size>std::streamoff(256u*1024u*1024u))throw std::runtime_error("size");
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(size));in.seekg(0);
    if(!in.read(reinterpret_cast<char*>(bytes.data()),static_cast<std::streamsize>(bytes.size())))throw std::runtime_error("read");
    auto a=Clock::now();
    auto h=parse_heif_typed(bytes);auto id=h.graph.items.primary_id;
    auto p=select_heif_direct(h,id);
    auto coded=parse_hevc_picture(bytes,*h.graph.items.find(id),*p.config);
    if(!inspect_hevc_scope(coded).initial_candidate())throw std::runtime_error("scope");
    validate_heif_direct_geometry(p,coded.sps.core.prefix);
    auto color=resolve_heif_color(coded.sps.vui,p.nclx);
    auto b=Clock::now();
    // Same production primitives and order as reconstruct_hevc_visible,
    // with the boundaries exposed only in this diagnostic executable.
    HevcDeblockMap map;
    std::vector<HevcFirstCtu> ctus;
    const auto& x=coded.sps.core.prefix;
    auto reconstructed=reconstruct_hevc_picture(coded,{},&map,[&](unsigned ox,unsigned oy,const HevcIntegratedCtu& ctu){
        unsigned side=1u<<x.ctb_log2;
        if(ox%side||oy%side||std::size_t(oy/side)*coded.ctb_width+ox/side!=ctus.size())
            throw std::runtime_error("phase CTU raster order");
        ctus.push_back(ctu.prefix);
    });
    auto r=Clock::now();
    const auto& sh=coded.slices.front().header;
    (void)hevc_deblock_planes(reconstructed,map,{sh.deblock_disabled,sh.beta_div2,sh.tc_div2,
        coded.pps.cb_offset,coded.pps.cr_offset});
    auto db=Clock::now();
    (void)hevc_sao_picture(reconstructed,x.ctb_log2,sh.sao_luma,sh.sao_chroma,ctus);
    auto sa=Clock::now();
    auto visible=hevc_conformance_crop(std::move(reconstructed),coded.sps);
    auto c=Clock::now();
    auto im=hevc_to_bgra(visible,color);
    auto d=Clock::now();
    im=apply_heif_transforms(std::move(im),p);
    auto e=Clock::now();
    std::uint64_t hash=14695981039346656037ull;
    for(auto v:im.pixels){hash^=v;hash*=1099511628211ull;}
    std::cout<<std::setprecision(12)<<"{\"width\":"<<im.width<<",\"height\":"<<im.height
        <<",\"parse_ms\":"<<ms(a,b)<<",\"visible_ms\":"<<ms(b,c)
        <<",\"reconstruction_ms\":"<<ms(b,r)
        <<",\"deblock_ms\":"<<ms(r,db)<<",\"sao_ms\":"<<ms(db,sa)
        <<",\"crop_ms\":"<<ms(sa,c)
        <<",\"color_ms\":"<<ms(c,d)<<",\"transform_ms\":"<<ms(d,e)
        <<",\"fnv64\":\""<<hash<<"\"}\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
