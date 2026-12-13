#include "av1_coeff_prefix.hpp"
#include <algorithm>
#include <iostream>
namespace {
void check(bool x){if(!x)throw std::runtime_error("AV1 coefficient prefix mismatch");}
constexpr unsigned dims[19][2]={{4,4},{8,8},{16,16},{32,32},{64,64},{4,8},{8,4},{8,16},{16,8},{16,32},{32,16},{32,64},{64,32},{4,16},{16,4},{8,32},{32,8},{16,64},{64,16}};
struct Fixture{std::array<unsigned,4> args;std::array<std::int64_t,6> expected;};
constexpr Fixture cases[]={
    {{918273,0,0,0},{1547183258u,1690,50200,50199,61287,4249}},
    {{1836546,1,0,0},{3120415880u,1690,38776,0,62093,3443}},
    {{2754819,2,1,0},{3388000276u,1690,51160,7352,63251,2285}},
    {{3673092,0,0,20},{1547183258u,1690,50200,50199,61287,4249}},
    {{4591365,1,0,20},{3120415880u,1690,38776,0,62093,3443}},
    {{5509638,2,1,20},{2508454909u,1690,44656,27855,63232,2304}},
    {{6427911,0,0,21},{2900382573u,1690,53696,53695,61553,3983}},
    {{7346184,1,0,21},{4081911715u,1690,47752,0,61980,3556}},
    {{8264457,2,1,21},{2355394819u,1690,54440,821,63257,2279}},
    {{9182730,0,0,60},{2900382573u,1690,53696,53695,61553,3983}},
    {{10101003,1,0,60},{4081911715u,1690,47752,0,61980,3556}},
    {{11019276,2,1,60},{584587260u,1690,47136,2244,63201,2335}},
    {{11937549,0,0,61},{1147418593u,1690,50200,50199,61678,3858}},
    {{12855822,1,0,61},{89819983u,1690,33880,0,62064,3472}},
    {{13774095,2,1,61},{2528784191u,1690,34568,23758,63163,2373}},
    {{14692368,0,0,120},{1147418593u,1690,50200,50199,61678,3858}},
    {{15610641,1,0,120},{89819983u,1690,33880,0,62064,3472}},
    {{16528914,2,1,120},{3058024801u,1690,41844,20330,63263,2273}},
    {{17447187,0,0,121},{3747608954u,1690,53696,53695,61539,3997}},
    {{18365460,1,0,121},{2534371320u,1690,38776,0,62164,3372}},
    {{19283733,2,1,121},{2658227709u,1690,55984,13581,63239,2297}},
    {{20202006,0,0,255},{3747608954u,1690,53696,53695,61539,3997}},
    {{21120279,1,0,255},{2534371320u,1690,38776,0,62164,3372}},
    {{22038552,2,1,255},{1773848912u,1690,38388,1753,63185,2351}}
};
}
namespace {
void inter_types(){
    struct Case{std::array<unsigned,3> args;std::array<std::int64_t,6> expected;};
    constexpr Case cases[]={
        {{0,0,918273},{606895077u,448,64528,64527,64115,1421}},
        {{1,0,1836546},{1972659429u,448,62894,0,64835,701}},
        {{2,0,2754819},{2745504450u,448,36576,27415,64784,752}},
        {{0,1,3673092},{1846059848u,448,41069,41068,65209,327}},
        {{1,1,4591365},{78251081u,448,42592,0,65313,223}},
        {{2,1,5509638},{3319778196u,448,56844,31414,64715,821}}
    };
    for(const auto& f:cases){
        const auto [kind,adapt,seed]=f.args;
        std::vector<std::uint8_t> raw(8192);std::uint32_t rng=seed,hash=2166136261u;
        for(auto& x:raw){rng=rng*1664525u+1013904223u;x=static_cast<std::uint8_t>(kind==0?0:kind==1?255:rng>>24);}
        cpv::Av1RangeDecoder d(raw,adapt!=0);cpv::Av1CoeffPrefixCdfs bank(100);
        auto add=[&](unsigned v){hash=(hash^v)*16777619u;};
        for(unsigned rep=0;rep<16;++rep)for(unsigned sz=0;sz<19;++sz)for(bool reduced:{false,true})for(unsigned q:{0u,100u})
            add(bank.inter_luma_type(d,sz,reduced,q));
        for(const auto& row:bank.inter1_rows())for(auto v:row)add(v);
        for(auto v:bank.inter2_row())add(v);
        for(const auto& row:bank.inter3_rows())for(auto v:row)add(v);
        const auto st=d.state();
        const std::array<std::int64_t,6> actual{hash,static_cast<std::int64_t>(st.symbols),st.range,st.value,st.remaining,static_cast<std::int64_t>(st.input_bits)};
        check(actual==f.expected);
    }
    for(unsigned sz=0;sz<19;++sz)for(bool reduced:{false,true})for(unsigned type=0;type<16;++type){
        const unsigned w=dims[sz][0],h=dims[sz][1],mx=std::max(w,h),mn=std::min(w,h);
        const bool allowed=type==0||(mx<=32&&((reduced||mx==32)?type==9:mn==16?type<12:true));
        check(cpv::av1_inter_chroma_tx_type(sz,reduced,false,type)==(allowed?type:0));
        check(cpv::av1_inter_chroma_tx_type(sz,reduced,true,type)==0);
    }
}
}
int main(){try{
    inter_types();
    unsigned id=0;
    for(const auto& f:cases){
        ++id;const auto [seed,kind,adapt,q]=f.args;
        std::vector<std::uint8_t> raw(8192);std::uint32_t rng=seed,hash=2166136261u;
        for(auto& x:raw){rng=rng*1664525u+1013904223u;x=static_cast<std::uint8_t>(kind==0?0:kind==1?255:rng>>24);}
        cpv::Av1RangeDecoder d(raw,adapt!=0);cpv::Av1CoeffPrefixCdfs bank(q);
        auto add=[&](unsigned v){hash=(hash^v)*16777619u;};
        for(unsigned rep=0;rep<4;++rep)for(unsigned i=0;i<19;++i)for(unsigned ctx=0;ctx<13;++ctx){
            const unsigned w=dims[i][0],h=dims[i][1];
            cpv::Av1CoeffNeighbor a{},b{};
            unsigned plane=ctx>=7?1+rep%2:0,bw=w,bh=h;
            if(ctx>=1&&ctx<=6){bw=w*2;
                constexpr unsigned av[]{0,0,2,4,2,2,4},bv[]{0,0,0,0,2,4,4};
                a.level=av[ctx];b.level=bv[ctx];
            }else if(ctx>=7){unsigned n=ctx-7;if(n>=3){bw=w*2;n-=3;}a.dc=n>=1?1:0;b.level=n>=2?4:0;}
            // Reverse edges in alternate requests; use clipped single-cell spans.
            if(rep%2)std::swap(a,b);
            cpv::Av1CoeffContext c{i,plane,bw,bh,std::span<const cpv::Av1CoeffNeighbor>(&a,1),std::span<const cpv::Av1CoeffNeighbor>(&b,1)};
            check(cpv::av1_all_zero_context(c)==ctx);add(ctx);add(bank.all_zero(d,c));
        }
        for(unsigned rep=0;rep<4;++rep)for(unsigned i=0;i<19;++i)for(unsigned y=0;y<13;++y)for(unsigned reduced=0;reduced<2;++reduced){
            const int filter=rep==1?static_cast<int>(y%5):-1;
            add(bank.luma_type(d,i,reduced!=0,rep==3?0:100,y,filter));
        }
        auto group=[&](const auto& g){for(const auto& x:g)for(const auto& row:x)for(auto v:row)add(v);};
        group(bank.zero_rows());group(bank.set1_rows());group(bank.set2_rows());
        const auto st=d.state();const std::array<std::int64_t,6> actual{hash,static_cast<std::int64_t>(st.symbols),st.range,st.value,st.remaining,static_cast<std::int64_t>(st.input_bits)};
        if(actual!=f.expected){std::cerr<<"fixture "<<id<<" expected:";for(auto x:f.expected)std::cerr<<' '<<x;std::cerr<<" actual:";for(auto x:actual)std::cerr<<' '<<x;std::cerr<<'\n';throw std::runtime_error("AV1 coefficient prefix fixture mismatch");}
    }
    for(unsigned i=0;i<19;++i)for(unsigned uv=0;uv<14;++uv){
        constexpr unsigned uv_map[]{0,1,2,0,3,1,2,2,1,3,1,2,3,0};
        check(cpv::av1_chroma_tx_type(i,false,false,uv)==(std::max(dims[i][0],dims[i][1])>=32?0:uv_map[uv]));
        check(cpv::av1_chroma_tx_type(i,true,true,uv)==0);
    }
    std::array<std::uint8_t,128> raw{};cpv::Av1RangeDecoder d(raw,false);cpv::Av1CoeffPrefixCdfs bank(100);
    cpv::Av1CoeffContext c{0,0,4,4,{},{}};
    auto p=cpv::read_av1_coeff_prefix(d,bank,c,false,false,100,0,-1,0);
    check(!p.all_zero&&p.tx_type==9&&p.eob==1&&d.state().symbols==3);
    raw.fill(255);cpv::Av1RangeDecoder e(raw,false);cpv::Av1CoeffPrefixCdfs b(100);
    p=cpv::read_av1_coeff_prefix(e,b,c,false,false,100,0,-1,0);
    check(p.all_zero&&p.tx_type==0&&p.eob==0&&e.state().symbols==1);
    std::cout<<"AV1 coefficient prefix: "<<std::size(cases)<<" streams, all 65 zero contexts, intra/inter TX sets and EOB gating PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
