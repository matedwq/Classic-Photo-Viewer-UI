#include "av1_intra_tools.hpp"
#include <iostream>
namespace {
void check(bool v){if(!v)throw std::runtime_error("AV1 intra tools mismatch");}
}
int main(){try{
    std::array<std::uint8_t,128> zero{},ones;ones.fill(255);
    cpv::Av1Sequence s;s.depth=8;s.filter_intra=1;
    cpv::Av1FramePrefix f;cpv::Av1FirstBlock b;b.mi_width=b.mi_height=2;
    cpv::Av1IntraPrefix m;m.y_mode=0;
    cpv::Av1RangeDecoder a(zero,false);
    auto v=cpv::read_av1_intra_tools(a,s,f,b,m);
    check(v.filter_mode==-1&&a.state().symbols==1&&v.y.empty());
    cpv::Av1RangeDecoder d(ones,false);
    v=cpv::read_av1_intra_tools(d,s,f,b,m);
    check(v.filter_mode==4&&d.state().symbols==2);
    f.screen_tools=1;
    cpv::Av1RangeDecoder e(ones,false);
    v=cpv::read_av1_intra_tools(e,s,f,b,m);
    check(v.y.size()==8&&v.y.front()==255&&v.y.back()==255&&v.filter_mode==-1);
    m.has_chroma=1;m.uv_mode=0;
    for(unsigned depth:{8u,10u,12u}){
        s.depth=depth;cpv::Av1RangeDecoder z(ones,false);
        v=cpv::read_av1_intra_tools(z,s,f,b,m);
        check(v.y.size()==8&&v.u.size()==8&&v.v.size()==8&&v.v[0]==(1u<<depth)-1&&v.filter_mode==-1);
    }
    // All-one symbols select the entire available cache before any new colors.
    const std::array<unsigned,8> cache{0,1,2,3,4,5,6,7};
    cpv::Av1IntraToolCdfs bank;
    cpv::Av1RangeDecoder cached(ones,false);
    v=cpv::read_av1_intra_tools(cached,bank,s,f,b,m,1,{cache,{},cache,{}});
    check(v.y_cache_size==8&&v.y_cache_used==8&&v.u_cache_size==8&&v.u_cache_used==8);
    check(v.y==std::vector<unsigned>(cache.begin(),cache.end())&&v.u==v.y);
    cpv::Av1RangeDecoder boundary(ones,false);
    v=cpv::read_av1_intra_tools(boundary,bank,s,f,b,m,16,{cache,{},cache,{}});
    check(v.y_cache_size==0&&v.y_cache_used==0&&v.u_cache_size==0&&v.u_cache_used==0);
    m.use_intrabc=1;
    cpv::Av1RangeDecoder c(zero,false);
    v=cpv::read_av1_intra_tools(c,s,f,b,m);check(v.deferred_intrabc&&c.state().symbols==0);
    m.use_intrabc=0;m.y_mode=1;m.uv_mode=1;
    v=cpv::read_av1_intra_tools(c,s,f,b,m);check(v.y.empty()&&v.u.empty()&&c.state().symbols==0);
    b.mi_width=3;bool threw=false;try{(void)cpv::read_av1_intra_tools(c,s,f,b,m);}catch(const std::runtime_error&){threw=true;}check(threw);
    std::cout<<"AV1 intra tools: palette YUV, 8/10/12 bit, filter intra, gating and bounds PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
