#include "av1_cdef_map.hpp"
#include "av1_prefilter_frame.hpp"
#include <algorithm>
#include <iostream>
#include <stdexcept>
namespace {
using namespace cpv;
void check(bool b){if(!b)throw std::runtime_error("AV1 CDEF map test");}
template<class F>void reject(F f){try{f();}catch(const std::runtime_error&){return;}throw std::runtime_error("invalid CDEF map accepted");}
void frame_test(){
    Av1CdefInput in;auto& f=in.raster;
    f.sequence.depth=8;f.sequence.cdef=1;f.sequence.mono=1;
    f.frame.width=15;f.frame.height=7;f.frame.mi_cols=4;f.frame.mi_rows=2;f.plane_count=1;
    auto& a=f.planes[0];a.width=15;a.height=7;a.stride=16;a.padded_height=8;a.pixels.resize(128);
    for(unsigned y=0;y<8;++y)for(unsigned x=0;x<16;++x)a.pixels[y*16+x]=100+(x+y)%7;
    const auto original=a.pixels;
    check(av1_cdef_frame(in).planes[0].pixels==original);
    in.blocks={{0,0,0,7,2,0,0,5},{8,0,0,7,2,0,0,5}};
    const auto filtered=av1_cdef_frame(in).planes[0].pixels;
    check(a.pixels==original&&filtered!=original);
    std::reverse(in.blocks.begin(),in.blocks.end());
    check(av1_cdef_frame(in).planes[0].pixels==filtered);
    in.blocks.push_back(in.blocks.front());reject([&]{av1_cdef_frame(in);});
    in.blocks.pop_back();in.blocks[0].x=16;reject([&]{av1_cdef_frame(in);});
    check(a.pixels==original);
}
void run(){
    frame_test();
    Av1Sequence s;s.depth=10;s.cdef=1;s.sx=s.sy=1;
    Av1FramePrefix f;f.width=9;f.height=7;f.mi_cols=4;f.mi_rows=2;
    Av1Quantization q;Av1FilterHeader h;h.cdef_bits=1;h.cdef_y_primary[1]=7;h.cdef_uv_secondary[1]=4;
    Av1CdefMap m(s,f,q,h);
    Av1LeafPrefix l;l.geometry={0,0,1,1,1,1,0};l.block.cdef_index=1;
    m.add(l);reject([&]{m.add(l);});reject([&]{m.finish();});
    for(unsigned y=0;y<2;++y)for(unsigned x=0;x<4;++x){
        if(!x&&!y)continue;
        l.geometry={y,x,1,1,1,1,0};l.block.skip=1;l.block.cdef_index=-1;m.add(l);
    }
    const auto v=m.finish();check(v.size()==1);
    const auto& a=v[0];check(a.x==0&&a.y==0&&a.index==1&&a.y_primary==28&&a.y_secondary==0&&
        a.uv_primary==0&&a.uv_secondary==16&&a.damping==5);
    reject([&]{m.finish();});
    f.intrabc=1;Av1CdefMap off(s,f,q,h);
    l.geometry={0,0,4,2,4,2,0};l.block.skip=0;l.block.cdef_index=-1;off.add(l);check(off.finish().empty());
    check(av1_cdef_adjust_primary(28,0)==0&&av1_cdef_adjust_primary(28,1)==7&&
          av1_cdef_adjust_primary(28,1u<<18)==28);
    check(av1_cdef_chroma_direction(0,1,0)==7&&av1_cdef_chroma_direction(3,1,0)==4&&
          av1_cdef_chroma_direction(3,1,1)==3);
    reject([&]{av1_cdef_chroma_direction(8,1,0);});
    std::array<std::uint16_t,128> samples{};
    for(unsigned y=0;y<8;++y)for(unsigned x=0;x<16;++x)samples[y*16+x]=static_cast<std::uint16_t>(y*80);
    auto p=av1_cdef_parameters(a,s,samples,16,8);
    check(p.direction==2&&p.y_direction==2&&p.uv_direction==0&&p.y_primary>0&&p.edges==2);
    auto right=a;right.x=8;p=av1_cdef_parameters(right,s,samples,16,8);check(p.edges==1);
    right.x=16;reject([&]{av1_cdef_parameters(right,s,samples,16,8);});
}
}
int main(){try{run();std::cout<<"AV1 CDEF decoded map and strength helpers PASS\n";return 0;}
catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
