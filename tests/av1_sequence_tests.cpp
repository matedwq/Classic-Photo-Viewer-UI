#include "av1_sequence.hpp"
#include <iostream>
#include <vector>
namespace {
void check(bool ok){if(!ok)throw std::runtime_error("AV1 sequence test mismatch");}
struct Writer{
    std::vector<std::uint8_t> data;unsigned bit{};
    void put(unsigned v,unsigned n){for(unsigned i=n;i;--i){if(bit%8==0)data.push_back(0);data.back()|=static_cast<std::uint8_t>(((v>>(i-1))&1u)<<(7-bit%8));++bit;}}
    void end(){put(1,1);while(bit%8)put(0,1);}
};
template<class E>void reject(std::span<const std::uint8_t> v){try{(void)cpv::parse_av1_sequence(v);}catch(const E&){return;}throw std::runtime_error("AV1 sequence accepted invalid/scope input");}
Writer reduced(unsigned profile,unsigned depth,bool mono,unsigned sx,unsigned sy,bool rgb=false){
    Writer w;w.put(profile,3);w.put(1,1);w.put(1,1);w.put(5,5);
    w.put(5,4);w.put(6,4);w.put(62,6);w.put(96,7);
    w.put(1,1);w.put(0,1);w.put(1,1);w.put(1,1);w.put(0,1);w.put(1,1);
    w.put(depth>8,1);if(profile==2&&depth>8)w.put(depth==12,1);
    if(profile!=1)w.put(mono,1);
    w.put(rgb,1);if(rgb){w.put(1,8);w.put(13,8);w.put(0,8);}
    if(!rgb){w.put(0,1);if(!mono&&profile==2&&depth==12){w.put(sx,1);if(sx)w.put(sy,1);}
        if(!mono&&sx&&sy)w.put(2,2);}
    if(!mono)w.put(1,1);
    w.put(1,1);w.end();return w;
}
Writer ordinary(bool timed=false,bool model=false){
    Writer w;w.put(0,3);w.put(0,1);w.put(0,1);w.put(timed||model,1);
    if(timed){w.put(1,32);w.put(25,32);w.put(1,1);w.put(1,1);w.put(0,1);}
    if(model){
        w.put(1,32);w.put(60,32);w.put(0,1);w.put(1,1);
        w.put(7,5);w.put(1,32);w.put(4,5);w.put(19,5);
    }
    w.put(1,1);w.put(timed,5);w.put(timed?0x103:0,12);w.put(8,5);w.put(1,1);
    if(model){w.put(1,1);w.put(20,8);w.put(10,8);w.put(1,1);}
    w.put(1,1);w.put(7,4);
    if(timed){w.put(0x101,12);w.put(3,5);w.put(1,1);w.put(2,4);}
    w.put(7,4);w.put(5,4);w.put(129,8);w.put(47,6);
    w.put(1,1);w.put(3,4);w.put(2,3); // 5+3=8 frame ID bits
    w.put(0,1);w.put(1,1);w.put(1,1);
    w.put(1,1);w.put(0,1);w.put(1,1);w.put(0,1);w.put(1,1);w.put(1,1);w.put(0,1);
    w.put(0,1);w.put(1,1);w.put(0,1);w.put(0,1);w.put(4,3);
    w.put(0,1);w.put(1,1);w.put(1,1);
    w.put(0,1);w.put(0,1);w.put(0,1);w.put(1,1);w.put(1,2);w.put(0,1);w.put(0,1);w.end();return w;
}
}
int main(){try{
    unsigned count=0;
    for(unsigned depth:{8u,10u,12u})for(unsigned format=0;format<4;++format){
        const bool mono=format==0;const unsigned sx=format!=3,sy=format<=1;
        const unsigned profile=depth==12?2u:format==3?1u:format==2?2u:0u;
        auto w=reduced(profile,depth,mono,sx,sy);
        auto s=cpv::parse_av1_sequence(w.data);
        check(s.profile==profile&&s.depth==depth&&s.mono==mono&&s.sx==sx&&s.sy==sy&&s.max_width==63&&s.max_height==97);
        check(s.reduced&&s.still_picture&&s.level==5&&!s.tier&&s.sb128&&!s.filter_intra&&s.intra_edge_filter&&s.superres&&!s.cdef&&s.restoration&&s.film_grain);
        check(s.chroma_position==(!mono&&sx&&sy?2u:0u)&&s.separate_uv_delta_q==!mono);
        for(std::size_t i=0;i<w.data.size();++i)reject<std::runtime_error>(std::span<const std::uint8_t>(w.data).first(i));
        w.data.push_back(1);reject<std::runtime_error>(w.data);++count;
    }
    auto rgb=reduced(1,10,false,0,0,true);auto c=cpv::parse_av1_sequence(rgb.data);
    check(c.full_range&&c.primaries==1&&c.transfer==13&&c.matrix==0&&!c.sx&&!c.sy);
    auto w=ordinary();auto s=cpv::parse_av1_sequence(w.data);
    check(!s.reduced&&!s.still_picture&&s.tier&&s.level==8&&s.initial_delay_present&&s.initial_delay_minus_one==7);
    check(s.max_width==130&&s.max_height==48&&s.frame_id_present&&s.delta_frame_id_length==5&&s.frame_id_length==8);
    check(s.interintra&&!s.masked_compound&&s.warped_motion&&!s.dual_filter&&s.order_hint&&s.jnt_comp&&!s.ref_frame_mvs&&s.screen_tools==1&&!s.integer_mv&&s.order_hint_bits==5);
    check(s.depth==8&&s.full_range&&s.sx&&s.sy&&s.chroma_position==1&&s.cdef&&s.restoration&&!s.film_grain);
    for(std::size_t i=0;i<w.data.size();++i)reject<std::runtime_error>(std::span<const std::uint8_t>(w.data).first(i));
    const std::uint8_t bad[]{0x08};reject<std::runtime_error>(bad);
    const std::uint8_t timing[]{0x04};reject<std::runtime_error>(timing);
    auto model=cpv::parse_av1_sequence(ordinary(false,true).data);
    check(model.model_present && model.removal_bits==5 && model.presentation_bits==20);
    auto timed=cpv::parse_av1_sequence(ordinary(true).data);
    check(timed.operating_mask==0x103 && timed.initial_delay_minus_one==7 && timed.max_width==130);
    const std::uint8_t profile[]{0xe0};reject<cpv::Av1SequenceUnsupported>(profile);
    // Two operating points can now encode an independent spatial base.
    // A count alone is a truncated header. Check longer truncated lists too.
    Writer truncated;truncated.put(0,7);truncated.put(1,5);
    reject<std::runtime_error>(truncated.data);
    Writer op;op.put(0,7);op.put(4,5);reject<std::runtime_error>(op.data);
    Writer invalidPair;invalidPair.put(0,7);invalidPair.put(1,5);invalidPair.put(0,12);
    reject<cpv::Av1SequenceUnsupported>(invalidPair.data);
    const std::uint8_t spatial[]{0x00,0x13,0x01,0x28,0x80,0x96,0x67,0xff,0xbf,0xdf,0xff,0x98,0x84};
    auto spatialHeader=cpv::parse_av1_sequence(spatial);
    check(spatialHeader.max_width==1024&&spatialHeader.max_height==768);
    const auto base=cpv::av1_layer_sequence(spatial,1,0,0);
    check(base.operating_mask==0x101&&base.max_width==1024);
    const auto low=cpv::av1_layer_sequence(ordinary(true).data,1,0,0);
    check(low.operating_mask==0x101&&low.initial_delay_minus_one==2&&low.level==3);
    for(std::size_t i=0;i<sizeof(spatial);++i)reject<std::runtime_error>(std::span(spatial).first(i));
    Writer layer;layer.put(0,12);layer.put(1,12);reject<cpv::Av1SequenceUnsupported>(layer.data);
    std::cout<<"AV1 sequence: "<<count<<" reduced color combinations, RGB, ordinary, bounded truncations and scope PASS\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
