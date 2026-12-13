#include "av1_tile_layout.hpp"
#include <iostream>
namespace {
void check(bool b){if(!b)throw std::runtime_error("AV1 tile layout mismatch");}
struct Writer{
    std::vector<std::uint8_t> data;unsigned pos{};
    void put(unsigned v,unsigned n){for(unsigned i=n;i;--i){if(pos%8==0)data.push_back(0);data.back()|=static_cast<std::uint8_t>(((v>>(i-1))&1u)<<(7-pos%8));++pos;}}
    void ns(unsigned v,unsigned n){unsigned w=0;for(unsigned t=n;t;t>>=1)++w;unsigned m=(1u<<w)-n;if(v<m)put(v,w-1);else put(v+m,w);}
};
cpv::Av1FramePrefix frame(unsigned w,unsigned h,unsigned offset=0){
    cpv::Av1FramePrefix f;f.width=w;f.height=h;f.mi_cols=2*((w+7)/8);f.mi_rows=2*((h+7)/8);f.tile_info_bit_offset=offset;return f;
}
void reject(std::span<const std::uint8_t> data,const cpv::Av1Sequence& s,const cpv::Av1FramePrefix& f){
    try{(void)cpv::parse_av1_tile_layout(data,s,f);}catch(const std::runtime_error&){return;}throw std::runtime_error("AV1 accepted invalid tile info");
}
}
int main(){try{
    cpv::Av1Sequence s;
    const std::uint8_t single[]{0x80};
    auto a=cpv::parse_av1_tile_layout(single,s,frame(63,47));
    check(a.uniform&&a.sb_cols==1&&a.sb_rows==1&&!a.size_bytes&&!a.context_id&&a.quant_bit_offset==1);
    check(a.col_starts==std::vector<unsigned>({0,16})&&a.row_starts==std::vector<unsigned>({0,12}));
    Writer w;w.put(5,3);w.put(1,1);w.put(1,1);w.put(0,1);w.put(1,1);w.put(0,1);w.put(3,2);w.put(2,2);
    a=cpv::parse_av1_tile_layout(w.data,s,frame(321,257,3));
    check(a.cols_log2==1&&a.rows_log2==1&&a.context_id==3&&a.size_bytes==3&&a.quant_bit_offset==w.pos);
    check(a.col_starts==std::vector<unsigned>({0,48,82})&&a.row_starts==std::vector<unsigned>({0,48,66}));
    reject(std::span<const std::uint8_t>(w.data).first(1),s,frame(321,257,3));
    s.sb128=1;Writer n;n.put(0,1);n.ns(0,5);n.ns(0,4);n.ns(0,3);n.ns(1,2);n.ns(1,4);n.ns(1,2);n.put(7,3);n.put(0,2);
    a=cpv::parse_av1_tile_layout(n.data,s,frame(513,385));
    check(!a.uniform&&a.cols_log2==2&&a.rows_log2==1&&a.context_id==7&&a.size_bytes==1&&a.quant_bit_offset==n.pos);
    check(a.col_starts==std::vector<unsigned>({0,32,64,96,130})&&a.row_starts==std::vector<unsigned>({0,64,98}));
    // Three actual columns with two column-index bits: context ID 3 is invalid.
    s.sb128=0;Writer bad;bad.put(1,1);bad.put(1,1);bad.put(1,1);bad.put(3,2);bad.put(0,2);
    reject(bad.data,s,frame(160,32));
    auto f=frame(64,64);f.mi_cols=0;reject(single,s,f);f=frame(64,64,9);reject(single,s,f);
    std::cout<<"AV1 tile layout: single/uniform/nonuniform, 64/128 SB, bit cursor and bounded rejection PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
