#include "av1_first_block.hpp"
#include <algorithm>
namespace cpv {
Av1FirstBlock read_av1_first_block(Av1RangeDecoder& d,const Av1Sequence& s,const Av1FramePrefix& f,
    const Av1Quantization& q,const Av1FilterHeader& h,unsigned y,unsigned x){
    const unsigned sb=s.sb128?32:16;
    if(s.sb128>1||s.mono>1||s.cdef>1||f.intrabc>1||!f.mi_rows||!f.mi_cols||
       f.mi_rows>16384||f.mi_cols>16384||x>=f.mi_cols||y>=f.mi_rows||x%sb||y%sb||
       q.segmentation>1||q.pre_skip>1||q.last_active>7||q.base_q>255||
       q.delta_q_res>3||q.delta_lf_res>3||q.delta_q_present>1||q.delta_lf_present>1||
       q.delta_lf_multi>1||h.cdef_bits>3||q.coded_lossless>1)
        throw std::runtime_error("AV1 first block context");
    Av1FirstBlock b;Av1PartitionCdfs bank;
    for(unsigned l=s.sb128?5:4;;--l){
        const unsigned n=1u<<l;
        const auto part=read_av1_partition(d,bank,l,0,y+n/2<f.mi_rows,x+n/2<f.mi_cols);
        b.partition_path.push_back(static_cast<unsigned>(part));
        b.mi_width=b.mi_height=n;
        switch(part){
        case Av1Partition::none:break;
        case Av1Partition::split:if(!l)throw std::runtime_error("AV1 partition depth");continue;
        case Av1Partition::horz:case Av1Partition::horz_b:b.mi_height=n/2;break;
        case Av1Partition::vert:case Av1Partition::vert_b:b.mi_width=n/2;break;
        case Av1Partition::horz_a:case Av1Partition::vert_a:b.mi_width=b.mi_height=n/2;break;
        case Av1Partition::horz4:b.mi_height=n/4;break;
        case Av1Partition::vert4:b.mi_width=n/4;break;
        default:throw std::runtime_error("AV1 partition type");
        }
        break;
    }
    if(!b.mi_width||!b.mi_height)throw std::runtime_error("AV1 invalid leaf size");
    std::array<std::uint16_t,3> skip_cdf{31671,32768,0};
    std::array<std::uint16_t,9> seg_cdf{5622,7893,16093,18233,27809,28373,32533,32768,0};
    auto segment=[&](){
        if(q.segmentation&&!b.skip)b.segment=d.symbol(seg_cdf);
        if(b.segment>q.last_active)throw std::runtime_error("AV1 invalid segment ID");
    };
    if(q.pre_skip)segment();
    b.skip=(q.pre_skip&&q.segmentation&&q.feature_enabled[b.segment*8+6])?1:d.symbol(skip_cdf);
    if(!q.pre_skip)segment();
    b.lossless=q.lossless[b.segment];
    if(!b.skip&&!q.coded_lossless&&s.cdef&&!f.intrabc)b.cdef_index=static_cast<int>(d.literal(h.cdef_bits));
    b.qindex=q.base_q;
    if(q.delta_q_present&&!(b.skip&&b.mi_width==sb&&b.mi_height==sb)){
        auto delta=[&](unsigned res,unsigned& count){
            std::array<std::uint16_t,5> cdf{28160,32120,32677,32768,0};
            unsigned n=d.symbol(cdf);++count;
            if(n==3){const auto bits=d.literal(3)+1;n=d.literal(bits)+(1u<<bits)+1;}
            const int v=static_cast<int>(n*(1u<<res));
            return n&&d.boolean()?-v:v;
        };
        b.qindex=static_cast<unsigned>(std::clamp(static_cast<int>(q.base_q)+delta(q.delta_q_res,b.delta_q_count),1,255));
        if(q.delta_lf_present){
            const unsigned n=q.delta_lf_multi?(s.mono?2:4):1;
            for(unsigned i=0;i<n;++i)b.delta_lf[i]=std::clamp(delta(q.delta_lf_res,b.delta_lf_count),-63,63);
        }
    }
    b.skip_count=skip_cdf.back();b.segment_count=seg_cdf.back();
    return b;
}
}
