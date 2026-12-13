#include "av1_first_block.hpp"
#include <iostream>
namespace {
void check(bool v){if(!v)throw std::runtime_error("AV1 first block mismatch");}
template<class F>void reject(F fn){try{fn();}catch(const std::runtime_error&){return;}throw std::runtime_error("AV1 first block accepted invalid context");}
}
int main(){try{
    std::array<std::uint8_t,128> zero{};
    cpv::Av1Sequence s;cpv::Av1FramePrefix f;cpv::Av1Quantization q;cpv::Av1FilterHeader h;
    f.mi_rows=f.mi_cols=32;q.base_q=90;q.delta_q_present=1;q.delta_lf_present=1;q.delta_lf_multi=1;s.cdef=1;h.cdef_bits=2;
    cpv::Av1RangeDecoder d(zero,true);
    auto b=cpv::read_av1_first_block(d,s,f,q,h,0,0);
    check(b.partition_path==std::vector<unsigned>{0}&&b.mi_width==16&&b.mi_height==16&&!b.skip&&b.segment==0&&b.cdef_index==0);
    check(b.qindex==90&&b.delta_lf==std::array<int,4>{}&&b.skip_count==1&&b.delta_q_count==1&&b.delta_lf_count==4);
    q.segmentation=q.pre_skip=1;q.feature_enabled[6]=1;
    cpv::Av1RangeDecoder e(zero,true);b=cpv::read_av1_first_block(e,s,f,q,h,0,0);
    check(b.skip&&b.segment==0&&b.segment_count==1&&!b.skip_count&&b.cdef_index==-1&&!b.delta_q_count&&!b.delta_lf_count);
    q={};q.coded_lossless=1;q.lossless[0]=1;
    f.mi_rows=f.mi_cols=2;
    cpv::Av1RangeDecoder g(zero,false);
    b=cpv::read_av1_first_block(g,s,f,q,h,0,0);
    check(b.partition_path==std::vector<unsigned>({3,3,3,0})&&b.mi_width==2&&b.mi_height==2&&b.lossless&&b.cdef_index==-1&&!b.skip_count);
    reject([&]{cpv::read_av1_first_block(g,s,f,q,h,1,0);});
    q.last_active=8;reject([&]{cpv::read_av1_first_block(g,s,f,q,h,0,0);});
    std::cout<<"AV1 first block: partition descent, segmentation/skip, CDEF, delta Q/LF and bounds PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
