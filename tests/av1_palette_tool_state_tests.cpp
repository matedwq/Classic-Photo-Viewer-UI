#include "av1_intra_tools.hpp"
#include <iostream>
#include <algorithm>
#include <bit>
namespace {
struct Fixture{std::array<unsigned,4> args;std::array<std::int64_t,6> expected;};
constexpr Fixture cases[]={
    {{918273,0,0,8},{9782342u,189,63084,63083,65254,282}},
    {{1836546,1,0,8},{790514537u,5876,42760,0,59240,6296}},
    {{2754819,2,1,8},{2744630428u,1574,35782,21550,63921,1615}},
    {{3673092,2,0,8},{3577551143u,1668,55448,37665,63816,1720}},
    {{4591365,0,0,10},{9782342u,189,63084,63083,65254,282}},
    {{5509638,1,0,10},{4062401897u,7070,42760,0,58046,7490}},
    {{6427911,2,1,10},{3041404248u,2796,41480,16702,62671,2865}},
    {{7346184,2,0,10},{2109874954u,1800,45368,13730,63695,1841}},
    {{8264457,0,0,12},{9782342u,189,63084,63083,65254,282}},
    {{9182730,1,0,12},{1687930217u,8264,42760,0,56852,8684}},
    {{10101003,2,1,12},{1673279293u,2189,59024,30298,63291,2245}},
    {{11019276,2,0,12},{1380176795u,2200,35336,13937,63276,2260}}
};
constexpr unsigned dims[22][2]={{1,1},{1,2},{2,1},{2,2},{2,4},{4,2},{4,4},{4,8},{8,4},{8,8},{8,16},{16,8},{16,16},{16,32},{32,16},{32,32},{1,4},{4,1},{2,8},{8,2},{4,16},{16,4}};
}
int main(){try{
    unsigned id=0;
    for(const auto& f:cases){
        ++id;const auto [seed,kind,adapt,depth]=f.args;
        std::vector<std::uint8_t> bytes(8192);std::uint32_t rng=seed,hash=2166136261u;
        for(auto& x:bytes){rng=rng*1664525u+1013904223u;x=static_cast<std::uint8_t>(kind==0?0:kind==1?255:rng>>24);}
        cpv::Av1RangeDecoder d(bytes,adapt!=0);cpv::Av1IntraToolCdfs bank;
        cpv::Av1Sequence s;s.depth=depth;s.filter_intra=1;
        cpv::Av1IntraTools previous;
        const std::array<unsigned,8> a{1,3,7,7,20,50,90,100},l{0,3,8,20,100,120,130,200};
        auto add=[&](std::uint32_t v){hash=(hash^v)*16777619u;};
        for(unsigned i=0;i<84;++i){
            const unsigned ctx=i%7,pc=(i/7)%3,row=i%4==0?16:18;
            cpv::Av1FirstBlock b;
            for(unsigned j=3;j<22;++j){auto w=dims[j][0],h=dims[j][1];if(std::max(w,h)<=16&&std::countr_zero(w)+std::countr_zero(h)==ctx+2){b.mi_width=w;b.mi_height=h;break;}}
            cpv::Av1FramePrefix frame;frame.screen_tools=i%7!=6;
            cpv::Av1IntraPrefix m;m.y_mode=m.uv_mode=0;m.has_chroma=i%5!=0;
            cpv::Av1PaletteNeighbors nb;
            if(pc){nb.above_y=a;nb.above_u=a;}
            if(pc==2){nb.left_y=l;nb.left_u=l;if(i%6==5&&!previous.y.empty())nb.left_y=previous.y;if(i%6==5&&!previous.u.empty())nb.left_u=previous.u;}
            auto p=cpv::read_av1_intra_tools(d,bank,s,frame,b,m,row,nb);
            for(const auto* v:{&p.y,&p.u,&p.v}){add(static_cast<std::uint32_t>(v->size()));for(auto x:*v)add(x);}
            add(static_cast<std::uint32_t>(p.filter_mode));previous=std::move(p);
        }
        for(const auto& p:bank.y_mode)for(const auto& row:p)for(auto v:row)add(v);
        auto group=[&](const auto& p){for(const auto& row:p)for(auto v:row)add(v);};
        group(bank.uv_mode);group(bank.y_size);group(bank.uv_size);group(bank.filter_use);for(auto v:bank.filter_mode)add(v);
        const auto st=d.state();const std::array<std::int64_t,6> actual{hash,static_cast<std::int64_t>(st.symbols),st.range,st.value,st.remaining,static_cast<std::int64_t>(st.input_bits)};
        if(actual!=f.expected){std::cerr<<"fixture "<<id<<" expected:";for(auto x:f.expected)std::cerr<<' '<<x;std::cerr<<" actual:";for(auto x:actual)std::cerr<<' '<<x;std::cerr<<'\n';throw std::runtime_error("AV1 palette tool state mismatch");}
    }
    std::cout<<"AV1 palette tool state: "<<std::size(cases)<<" fixtures, 1008 prefixes, persistent CDF and neighbor color cache PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
