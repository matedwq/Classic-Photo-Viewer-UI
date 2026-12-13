#include "av1_frame_prefix.hpp"
#include <iostream>
#include <vector>
namespace {
void check(bool yes){if(!yes)throw std::runtime_error("AV1 frame prefix mismatch");}
struct Writer {
    std::vector<std::uint8_t> data;unsigned pos{};
    void put(unsigned v,unsigned n){for(unsigned i=n;i;--i){if(pos%8==0)data.push_back(0);data.back()|=static_cast<std::uint8_t>(((v>>(i-1))&1u)<<(7-pos%8));++pos;}}
};
cpv::Av1Sequence context(bool reduced){
    cpv::Av1Sequence s;s.reduced=reduced;s.still_picture=reduced;s.width_bits=8;s.height_bits=7;
    s.max_width=192;s.max_height=97;return s;
}
template<class E>void reject(std::span<const std::uint8_t> b,const cpv::Av1Sequence& s){
    try{(void)cpv::parse_av1_frame_prefix(b,s);}catch(const E&){return;}throw std::runtime_error("unexpected AV1 prefix acceptance");
}
void reduced(){
    auto s=context(true);Writer w;
    w.put(0,1);w.put(1,1);w.put(0,1);w.put(0,1);w.put(1,1);
    auto f=cpv::parse_av1_frame_prefix(w.data,s);
    check(f.frame_type==0&&f.show_frame&&f.error_resilient&&f.refresh_flags==255&&f.primary_ref==7);
    check(!f.disable_cdf&&f.screen_tools&&!f.integer_mv_signaled&&f.integer_mv&&f.intrabc&&f.disable_end_cdf);
    check(f.width==192&&f.height==97&&f.render_width==192&&f.render_height==97&&f.mi_cols==48&&f.mi_rows==26);
    check(f.tile_info_bit_offset==w.pos);
    s.screen_tools=0;Writer z;z.put(1,1);z.put(0,1);
    auto g=cpv::parse_av1_frame_prefix(z.data,s);check(!g.screen_tools&&!g.intrabc&&g.disable_cdf&&g.disable_end_cdf&&g.tile_info_bit_offset==2);
}
void ordinary(){
    auto s=context(false);s.frame_id_present=1;s.frame_id_length=6;s.order_hint=1;s.order_hint_bits=5;s.superres=1;
    Writer w;w.put(0,1);w.put(0,2);w.put(1,1); // shown keyframe
    w.put(0,1);w.put(1,1);w.put(1,1); // CDF, screen tools, integer MV
    w.put(43,6);w.put(1,1);w.put(19,5); // frame id, override, hint
    w.put(159,8);w.put(79,7); // 160 x 80
    w.put(1,1);w.put(7,3); // superres denominator 16
    w.put(1,1);w.put(199,16);w.put(99,16); // render 200 x 100
    w.put(0,1); // end CDF enabled
    auto f=cpv::parse_av1_frame_prefix(w.data,s);
    check(f.current_frame_id==43&&f.order_hint==19&&f.size_override&&f.integer_mv_signaled&&f.integer_mv);
    check(f.upscaled_width==160&&f.width==80&&f.height==80&&f.use_superres&&f.superres_denom==16);
    check(f.render_different&&f.render_width==200&&f.render_height==100&&!f.intrabc&&!f.disable_end_cdf);
    check(f.mi_cols==20&&f.mi_rows==20&&f.tile_info_bit_offset==w.pos);
    for(std::size_t n=0;n<w.data.size();++n)reject<std::runtime_error>(std::span<const std::uint8_t>(w.data).first(n),s);
    auto fixed=context(false);fixed.screen_tools=1;fixed.integer_mv=0;Writer a;
    a.put(0,1);a.put(0,2);a.put(1,1);a.put(1,1);a.put(0,1);a.put(0,1);a.put(1,1);
    auto g=cpv::parse_av1_frame_prefix(a.data,fixed);check(g.screen_tools&&!g.integer_mv_signaled&&g.intrabc&&g.disable_end_cdf&&g.tile_info_bit_offset==8);
}
}
int main(){try{
    reduced();ordinary();
    auto s=context(false);const std::uint8_t show_existing[]{0x80},inter[]{0x30},hidden[]{0},empty[]{0};
    reject<cpv::Av1FrameUnsupported>(show_existing,s);reject<cpv::Av1FrameUnsupported>(inter,s);reject<cpv::Av1FrameUnsupported>(hidden,s);
    reject<std::runtime_error>(std::span<const std::uint8_t>(empty).first(0),s);
    Writer w;w.put(0,1);w.put(0,2);w.put(1,1);w.put(0,1);w.put(0,1);w.put(1,1);w.put(255,8);w.put(0,7);
    reject<std::runtime_error>(w.data,s);
    s.width_bits=0;reject<std::runtime_error>(w.data,s);
    std::cout<<"AV1 frame prefix: reduced/ordinary, CDF, frame IDs, superres/render, tile offset and bounded rejection PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
