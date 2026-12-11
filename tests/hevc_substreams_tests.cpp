#include "hevc_substreams.hpp"
#include <iostream>
#include <stdexcept>
int main(){try{
    using namespace cpv;
    auto n=decode_hevc_nal(std::vector<std::uint8_t>{0x26,1,0x80,0,0,3,1,0x80,0,0,3,2,0x80});
    HevcIdrSlice h;h.data_ebsp_offset=h.data_rbsp_offset=1;h.entry_sizes_ebsp={4,1};
    auto a=map_hevc_substreams(n,h);
    if(a.size()!=3||a[0].ebsp_size!=4||a[0].rbsp_size!=3||a[1].rbsp_size!=1||a[2].rbsp_size!=4||a[2].rbsp_offset!=5)return 1;
    unsigned rejected=0;
    auto bad=[&](const HevcNal& x,const HevcIdrSlice& y){try{(void)map_hevc_substreams(x,y);}catch(const std::runtime_error&){++rejected;}};
    h.entry_sizes_ebsp={2,1};bad(n,h); // second subset contains only EPB
    h.entry_sizes_ebsp={0};bad(n,h);
    h.entry_sizes_ebsp={10};bad(n,h);
    h.entry_sizes_ebsp={};h.data_rbsp_offset=2;bad(n,h);
    h.data_rbsp_offset=1;auto copy=n;copy.prevention_offsets={3,3};bad(copy,h);
    copy=n;copy.prevention_offsets={99};bad(copy,h);
    HevcPicture p;auto& x=p.sps.core.prefix;
    x.chroma=1;x.luma_depth=x.chroma_depth=8;x.sublayers=1;x.ptl.general.idc=1;
    p.vps.prefix.sublayers=p.vps.prefix.layers=1;p.slices.resize(1);
    auto c=inspect_hevc_scope(p);if(c.sample!=HevcSampleClass::yuv420_8||!c.initial_candidate())return 1;
    x.luma_depth=x.chroma_depth=10;x.ptl.general.idc=0;x.ptl.general.compatibility=0x20000000;
    c=inspect_hevc_scope(p);if(c.sample!=HevcSampleClass::yuv420_10||!c.initial_candidate())return 1;
    x.ptl.general.idc=4;x.ptl.general.compatibility=0x08000000u;x.ptl.general.constraints=0x9db800000000ULL;
    if(!inspect_hevc_scope(p).initial_candidate())return 1;
    for(auto bit:{34u,35u,36u,37u,38u,39u,40u,41u,42u,43u}){
        x.ptl.general.constraints^=1ULL<<bit;
        if(!(inspect_hevc_scope(p).deferred_flags&scope_profile))return 1;
        x.ptl.general.constraints^=1ULL<<bit;
    }
    x.ptl.general.compatibility=0;
    if(!(inspect_hevc_scope(p).deferred_flags&scope_profile))return 1;
    x.ptl.general.compatibility=0x08000000u;
    p.pps.transform_skip=true;
    if(inspect_hevc_scope(p).initial_candidate()||!(inspect_hevc_scope(p).deferred_flags&scope_transform_skip))return 1;
    p.pps.transform_skip=false;
    p.sps.range_flags=1;
    if(inspect_hevc_scope(p).initial_candidate()||!(inspect_hevc_scope(p).deferred_flags&scope_range_tools))return 1;
    p.sps.range_flags=0;
    x.chroma=0;x.ptl.general.idc=4;
    c=inspect_hevc_scope(p);if(c.sample!=HevcSampleClass::mono10||!c.initial_candidate())return 1;
    x.chroma=2;x.ptl.general.space=1;x.sublayers=2;p.sps.core.pcm=p.sps.core.scaling_enabled=true;
    p.pps.transform_skip=p.pps.transquant_bypass=p.pps.tiles=p.pps.wpp=true;p.sps.range_flags=1;
    p.slices.resize(2);p.sps.vui.emplace().field_seq=true;
    c=inspect_hevc_scope(p);
    if(c.sample!=HevcSampleClass::outside||c.deferred_flags!=4095||c.initial_candidate()||rejected!=6)return 1;
    std::cout<<"HEVC substreams: EBSP/RBSP exact, 6 invalid, scope classification including Main10 Intra signature and negative tools PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
