#include "av1_intra_prefix.hpp"
#include <iostream>
namespace {
void check(bool v){if(!v)throw std::runtime_error("AV1 intra prefix mismatch");}
template<class F>void reject(F fn){try{fn();}catch(const std::runtime_error&){return;}throw std::runtime_error("AV1 intra prefix accepted invalid context");}
}
int main(){try{
    std::array<std::uint8_t,128> zero{},ones,vertical{};ones.fill(255);vertical[0]=128;
    cpv::Av1Sequence s;cpv::Av1FramePrefix f;cpv::Av1FirstBlock b;
    f.mi_rows=f.mi_cols=32;b.mi_width=b.mi_height=2;
    s.mono=1;
    cpv::Av1RangeDecoder d(zero,true);
    auto a=cpv::read_av1_intra_prefix(d,s,f,b,0,0);
    check(a.y_mode==0&&a.uv_mode==-1&&!a.has_chroma&&d.state().symbols==1);
    cpv::Av1RangeDecoder v(vertical,false);
    a=cpv::read_av1_intra_prefix(v,s,f,b,0,0);
    check(a.y_mode==1&&a.angle_y>=-3&&a.angle_y<=3&&v.state().symbols==2);
    b.mi_width=b.mi_height=1;
    cpv::Av1RangeDecoder small(vertical,false);
    a=cpv::read_av1_intra_prefix(small,s,f,b,0,0);
    check(a.y_mode==1&&!a.angle_y&&small.state().symbols==1);
    s.mono=0;s.sx=s.sy=1;
    cpv::Av1RangeDecoder sub(zero,false);
    a=cpv::read_av1_intra_prefix(sub,s,f,b,0,0);check(!a.has_chroma&&sub.state().symbols==1);
    b.mi_width=b.mi_height=2;b.lossless=1;
    cpv::Av1RangeDecoder cfl(ones,true);
    a=cpv::read_av1_intra_prefix(cfl,s,f,b,0,0);
    check(a.has_chroma&&a.cfl_allowed&&a.y_mode==12&&a.uv_mode==13&&a.alpha_u==16&&a.alpha_v==16&&cfl.state().symbols==5);
    b.mi_width=b.mi_height=16;b.lossless=0;
    cpv::Av1RangeDecoder large(ones,false);
    a=cpv::read_av1_intra_prefix(large,s,f,b,0,0);check(!a.cfl_allowed&&a.uv_mode==12);
    f.intrabc=1;
    cpv::Av1RangeDecoder copy(ones,false);
    a=cpv::read_av1_intra_prefix(copy,s,f,b,0,0);
    check(a.use_intrabc&&a.y_mode==-1&&a.uv_mode==-1&&copy.state().symbols==1);
    cpv::Av1RangeDecoder normal(zero,false);
    a=cpv::read_av1_intra_prefix(normal,s,f,b,0,0);
    check(!a.use_intrabc&&a.y_mode==0&&a.uv_mode==0&&normal.state().symbols==3);
    reject([&]{cpv::read_av1_intra_prefix(normal,s,f,b,1,0);});
    b.mi_width=3;reject([&]{cpv::read_av1_intra_prefix(normal,s,f,b,0,0);});
    std::cout<<"AV1 intra prefix: luma/chroma modes, angles, CfL, chroma presence, IntraBC flag and bounds PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
