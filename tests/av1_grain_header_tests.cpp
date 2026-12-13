#include "av1_grain_header.hpp"
#include <iostream>
namespace {
void check(bool ok){if(!ok)throw std::runtime_error("AV1 grain header mismatch");}
struct Writer {
    std::vector<std::uint8_t> data;unsigned pos{};
    void put(unsigned v,unsigned n){for(unsigned i=n;i;--i){if(pos%8==0)data.push_back(0);data.back()|=static_cast<std::uint8_t>(((v>>(i-1))&1u)<<(7-pos%8));++pos;}}
    void align(){while(pos%8)put(0,1);}
};
void reject(std::span<const std::uint8_t> d,const cpv::Av1Sequence& s,const cpv::Av1FramePrefix& f,const cpv::Av1FilterHeader& h,unsigned type){
    try{(void)cpv::parse_av1_grain_header(d,s,f,h,type);}catch(const std::runtime_error&){return;}throw std::runtime_error("AV1 accepted invalid grain header");
}
}
int main(){try{
    cpv::Av1Sequence s;cpv::Av1FramePrefix f;cpv::Av1FilterHeader h;
    h.grain_bit_offset=3;
    const std::uint8_t frame[]{0xa0,0x7f},bad[]{0xb0,0x7f},head[]{0xb0,0},badhead[]{0xa0},notile[]{0xa0};
    auto g=cpv::parse_av1_grain_header(frame,s,f,h,6);
    check(!g.apply&&g.syntax_end_bit==3&&g.header_bytes==1);
    g=cpv::parse_av1_grain_header(head,s,f,h,3);check(g.syntax_end_bit==3&&g.header_bytes==2);
    reject(bad,s,f,h,6);reject(badhead,s,f,h,3);reject(notile,s,f,h,6);
    s.film_grain=1;s.mono=1;h.grain_bit_offset=0;
    Writer w;w.put(1,1);w.put(65535,16);w.put(2,4);w.put(0,8);w.put(255,8);w.put(255,8);w.put(12,8);
    w.put(3,2);w.put(3,2);for(unsigned i=0;i<24;++i)w.put(i==0?0:i==23?255:128,8);
    w.put(2,2);w.put(1,2);w.put(1,1);w.put(0,1);
    auto end=w.pos;w.align();auto bytes=w.data.size();w.put(0x77,8);
    g=cpv::parse_av1_grain_header(w.data,s,f,h,6);
    check(g.apply&&g.seed==65535&&g.y_values==std::vector<unsigned>({0,255})&&g.y_scaling==std::vector<unsigned>({255,12}));
    check(g.ar_y.size()==24&&g.ar_y.front()==-128&&g.ar_y.back()==127&&g.ar_cb.empty()&&g.ar_cr.empty());
    check(g.scaling_minus8==3&&g.lag==3&&g.coeff_shift_minus6==2&&g.scale_shift==1&&g.overlap&&!g.clip&&g.syntax_end_bit==end&&g.header_bytes==bytes);
    for(std::size_t n=0;n<w.data.size();++n)reject(std::span<const std::uint8_t>(w.data).first(n),s,f,h,6);
    s.mono=0;s.sx=s.sy=1;Writer c;c.put(1,1);c.put(123,16);c.put(1,4);c.put(80,8);c.put(120,8);c.put(1,1);
    c.put(0,2);c.put(0,2);c.put(0,8);c.put(255,8);c.put(0,2);c.put(0,2);c.put(0,1);c.put(1,1);
    end=c.pos;c.put(1,1);c.align();
    g=cpv::parse_av1_grain_header(c.data,s,f,h,3);
    check(g.chroma_from_luma&&g.ar_y.empty()&&g.ar_cb==std::vector<int>{-128}&&g.ar_cr==std::vector<int>{127}&&g.clip&&g.syntax_end_bit==end);
    Writer d;d.put(1,1);d.put(0,16);d.put(15,4);reject(d.data,s,f,h,3);
    Writer dup;dup.put(1,1);dup.put(0,16);dup.put(2,4);dup.put(42,8);dup.put(10,8);dup.put(42,8);dup.put(20,8);reject(dup.data,s,f,h,3);
    const std::uint8_t inactive[]{0x40};g=cpv::parse_av1_grain_header(inactive,s,f,h,3);check(!g.apply&&g.syntax_end_bit==1&&g.header_bytes==1);
    reject(inactive,s,f,h,5);
    std::cout<<"AV1 grain header: points, AR coefficients, mono/chroma, inactive, exact termination and bounded rejection PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
