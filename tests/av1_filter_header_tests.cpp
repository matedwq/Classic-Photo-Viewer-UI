#include "av1_filter_header.hpp"
#include <iostream>
#include <vector>
namespace {
void check(bool ok){if(!ok)throw std::runtime_error("AV1 filter header mismatch");}
struct Writer{
    std::vector<std::uint8_t> data;unsigned pos{};
    void put(unsigned v,unsigned n){for(unsigned i=n;i;--i){if(pos%8==0)data.push_back(0);data.back()|=static_cast<std::uint8_t>(((v>>(i-1))&1u)<<(7-pos%8));++pos;}}
    void sign(int v){put(static_cast<unsigned>(v)&127u,7);}
};
void reject(std::span<const std::uint8_t> data,const cpv::Av1Sequence& s,const cpv::Av1FramePrefix& f,const cpv::Av1Quantization& q){
    try{(void)cpv::parse_av1_filter_header(data,s,f,q);}catch(const std::runtime_error&){return;}
    throw std::runtime_error("AV1 filter header accepted invalid context/data");
}
}
int main(){try{
    cpv::Av1Sequence s;cpv::Av1FramePrefix f;cpv::Av1Quantization q;
    f.width=f.upscaled_width=321;f.height=257;s.sx=s.sy=s.cdef=s.restoration=1;
    Writer w;w.put(5,3);q.filter_bit_offset=3;
    for(auto level:{17u,23u,31u,63u})w.put(level,6);
    w.put(5,3);w.put(1,1);w.put(1,1);
    for(unsigned i=0;i<8;++i){w.put(i==0||i==7,1);if(i==0)w.sign(-64);if(i==7)w.sign(63);}
    w.put(1,1);w.sign(-13);w.put(0,1);
    w.put(2,2);w.put(1,2);
    w.put(9,4);w.put(3,2);w.put(7,4);w.put(2,2);
    w.put(15,4);w.put(1,2);w.put(2,4);w.put(3,2);
    w.put(1,2);w.put(2,2);w.put(3,2);w.put(1,1);w.put(1,1);w.put(1,1);
    w.put(1,1);w.put(1,1);
    const auto a=cpv::parse_av1_filter_header(w.data,s,f,q);
    check(a.levels==std::array<unsigned,4>{17,23,31,63}&&a.sharpness==5&&a.delta_enabled&&a.delta_update);
    check(a.ref_delta==std::array<int,8>{-64,0,0,0,-1,0,-1,63}&&a.mode_delta==std::array<int,2>{-13,0});
    check(a.ref_update[0]&&a.ref_update[7]&&a.mode_update[0]&&!a.mode_update[1]);
    check(a.cdef_damping==5&&a.cdef_bits==1&&a.cdef_y_primary[0]==9&&a.cdef_y_secondary[0]==4&&a.cdef_uv_secondary[1]==4);
    check(a.cdef_y_primary[1]==15&&a.cdef_y_secondary[1]==1&&a.cdef_uv_primary[0]==7&&a.cdef_uv_secondary[0]==2);
    check(a.restoration_type==std::array<unsigned,3>{1,2,3}&&a.restoration_shift==2&&a.restoration_uv_shift==1);
    check(a.restoration_size==std::array<unsigned,3>{256,128,128}&&a.tx_mode==2&&a.reduced_tx_set&&a.grain_bit_offset==w.pos);
    for(std::size_t n=0;n<w.data.size();++n)reject(std::span<const std::uint8_t>(w.data).first(n),s,f,q);
    q.filter_bit_offset=0;s.mono=s.sb128=1;Writer m;
    m.put(0,6);m.put(0,6);m.put(0,3);m.put(0,1);
    m.put(0,2);m.put(0,2);m.put(4,4);m.put(3,2);
    m.put(2,2);m.put(0,1);m.put(0,1);m.put(0,1);
    auto x=cpv::parse_av1_filter_header(m.data,s,f,q);
    check(!x.delta_enabled&&x.levels==std::array<unsigned,4>{0,0,0,0}&&x.cdef_y_secondary[0]==4&&!x.cdef_uv_primary[0]);
    check(x.restoration_type[0]==2&&x.restoration_shift==1&&x.restoration_size[0]==128&&x.tx_mode==1&&x.grain_bit_offset==m.pos);
    // Coded lossless can still use restoration if super-resolution is active.
    q.coded_lossless=1;f.upscaled_width=400;Writer l;
    l.put(3,2);l.put(1,1);l.put(1,1);
    x=cpv::parse_av1_filter_header(l.data,s,f,q);
    check(x.tx_mode==0&&x.restoration_type[0]==3&&x.restoration_size[0]==256&&x.reduced_tx_set&&x.grain_bit_offset==l.pos);
    q.all_lossless=1;f.upscaled_width=f.width;const std::uint8_t skip[]{0x80};
    x=cpv::parse_av1_filter_header(skip,s,f,q);check(x.grain_bit_offset==1&&!x.tx_mode&&x.reduced_tx_set&&!x.restoration_type[0]&&x.cdef_damping==3);
    q.all_lossless=q.coded_lossless=0;f.intrabc=1;const std::uint8_t intra[]{0x40};
    x=cpv::parse_av1_filter_header(intra,s,f,q);check(x.grain_bit_offset==2&&x.tx_mode==1&&x.reduced_tx_set&&!x.restoration_type[0]);
    q.filter_bit_offset=8;reject(intra,s,f,q);q.filter_bit_offset=0;f.frame_type=1;reject(intra,s,f,q);
    std::cout<<"AV1 filter header: loop deltas, CDEF, restoration shifts, lossless/intrabc, TX mode and bounded cursor PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
