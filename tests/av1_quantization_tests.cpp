#include "av1_quantization.hpp"
#include <iostream>
#include <vector>
namespace {
void check(bool ok){if(!ok)throw std::runtime_error("AV1 quantization mismatch");}
struct Writer{
    std::vector<std::uint8_t> data;unsigned pos{};
    void put(unsigned v,unsigned n){for(unsigned i=n;i;--i){if(pos%8==0)data.push_back(0);data.back()|=static_cast<std::uint8_t>(((v>>(i-1))&1u)<<(7-pos%8));++pos;}}
    void delta(int v){put(v!=0,1);if(v)put(static_cast<unsigned>(v)&127u,7);}
};
void reject(std::span<const std::uint8_t> b,const cpv::Av1Sequence& s,const cpv::Av1FramePrefix& f,const cpv::Av1TileLayout& t){
    try{(void)cpv::parse_av1_quantization(b,s,f,t);}catch(const std::runtime_error&){return;}throw std::runtime_error("AV1 accepted invalid quantization");
}
}
int main(){try{
    cpv::Av1Sequence s;cpv::Av1FramePrefix f;cpv::Av1TileLayout t;
    f.width=f.upscaled_width=63;f.height=47;s.mono=1;
    Writer z;z.put(0,8);z.delta(0);z.put(0,1);z.put(0,1);
    auto q=cpv::parse_av1_quantization(z.data,s,f,t);
    check(q.coded_lossless&&q.all_lossless&&q.filter_bit_offset==11&&!q.segmentation&&!q.delta_q_present);
    f.upscaled_width=64;q=cpv::parse_av1_quantization(z.data,s,f,t);check(q.coded_lossless&&!q.all_lossless);
    f.upscaled_width=f.width;s.mono=0;s.separate_uv_delta_q=1;
    Writer w;w.put(5,3);t.quant_bit_offset=3;
    w.put(100,8);w.delta(-64);w.put(1,1);w.delta(63);w.delta(-1);w.delta(2);w.delta(-3);
    w.put(1,1);w.put(2,4);w.put(7,4);w.put(15,4);w.put(1,1);
    for(unsigned i=0;i<8;++i)for(unsigned j=0;j<8;++j){
        bool on=(i==0&&j==0)||(i==1&&j==1)||(i==2&&j==5)||(i==7&&j==7);
        w.put(on,1);if(!on)continue;
        if(j==0)w.put(256,9);if(j==1)w.put(64,7);if(j==5)w.put(7,3);
    }
    w.put(1,1);w.put(2,2);w.put(1,1);w.put(3,2);w.put(1,1);
    q=cpv::parse_av1_quantization(w.data,s,f,t);
    check(q.base_q==100&&q.y_dc==-64&&q.u_dc==63&&q.u_ac==-1&&q.v_dc==2&&q.v_ac==-3&&q.diff_uv);
    check(q.using_qmatrix&&q.qm_y==2&&q.qm_u==7&&q.qm_v==15);
    check(q.segmentation&&q.update_map&&q.update_data&&!q.temporal_update&&q.pre_skip&&q.last_active==7);
    check(q.feature_data[0]==-255&&q.feature_data[9]==-63&&q.feature_data[21]==7&&q.feature_enabled[63]&&q.feature_data[63]==0);
    check(q.segment_q[0]==0&&q.segment_q[1]==100&&!q.coded_lossless&&!q.lossless[0]);
    check(q.delta_q_present&&q.delta_q_res==2&&q.delta_lf_present&&q.delta_lf_res==3&&q.delta_lf_multi&&q.filter_bit_offset==w.pos);
    for(std::size_t n=0;n<w.data.size();++n)reject(std::span<const std::uint8_t>(w.data).first(n),s,f,t);
    t.quant_bit_offset=0;s.separate_uv_delta_q=0;f.intrabc=1;
    Writer u;u.put(8,8);u.delta(0);u.delta(3);u.delta(-4);u.put(1,1);u.put(6,4);u.put(9,4);
    u.put(0,1);u.put(1,1);u.put(3,2);
    q=cpv::parse_av1_quantization(u.data,s,f,t);
    check(q.v_dc==3&&q.v_ac==-4&&q.qm_v==9&&!q.delta_lf_present&&q.delta_q_res==3&&q.filter_bit_offset==u.pos);
    f.frame_type=1;reject(u.data,s,f,t);f.frame_type=0;t.quant_bit_offset=100000;reject(u.data,s,f,t);
    std::cout<<"AV1 quantization: signed deltas, matrices, 64 segment features, clipping, lossless, delta LF and bounded rejection PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
