#include "av1_dequant.hpp"
#include <array>
#include <iostream>
#include <source_location>
#include <string>
namespace {
using namespace cpv;
void check(bool v,const std::source_location loc=std::source_location::current()){
    if(!v)throw std::runtime_error("AV1 dequant mismatch at line "+std::to_string(loc.line()));
}
template<class F>void reject(F f){bool bad=false;try{f();}catch(const std::runtime_error&){bad=true;}check(bad);}
void add(std::uint32_t& h,std::uint32_t v){h=(h^v)*16777619u;}
void tables(){
    std::uint32_t h=2166136261u;
    for(unsigned depth:{8u,10u,12u})for(bool dc:{false,true})for(int q=-1;q<=256;++q)
        add(h,av1_quant_step(depth,dc,q));
    check(h==1582621343u);
    h=2166136261u;
    for(unsigned l=0;l<16;++l)for(unsigned p=0;p<3;++p)for(unsigned t=0;t<19;++t)
        for(unsigned i=0;i<av1_coeff_geometry(t).count;++i)add(h,av1_qmatrix_weight(l,p,t,i));
    check(h==885495491u);
}
void vectors(){
    constexpr std::array<std::int32_t,16> levels{0,1,-1,2,-2,15,-15,1048575,-1048575,65535,-65535,1024,-1024,0,7,-7};
    constexpr std::array<std::uint32_t,3> hashes{1898798205u,4169467745u,3036728827u};
    for(unsigned depth:{8u,10u,12u}){
        Av1Sequence s;s.depth=depth;
        std::uint32_t h=2166136261u;
        for(unsigned p=0;p<3;++p)for(unsigned t=0;t<19;++t)for(unsigned l=0;l<16;++l)for(unsigned mode=0;mode<4;++mode){
            Av1Quantization q;Av1FirstBlock b;
            q.base_q=(t*17+l*11+p*29)%256;b.qindex=(l*31+t*13+p*17)%256;b.segment=3;
            q.segmentation=q.delta_q_present=mode!=0;q.feature_enabled[24]=1;
            q.feature_data[24]=mode==1?255:mode==2?-255:mode==3?-80+static_cast<int>(l)*10:0;
            q.y_dc=-64;q.u_dc=63;q.u_ac=-7;q.v_dc=19;q.v_ac=-11;
            b.lossless=mode==2;q.using_qmatrix=mode!=0;
            q.qm_y=l;q.qm_u=(l+3)%16;q.qm_v=(l+6)%16;
            const unsigned type=mode==3?9u:0u;
            const auto d=av1_dequant_params(s,q,b,p,t,type);
            for(auto v:{d.qindex,d.dc,d.ac,d.matrix_level,d.denom})add(h,v);
            const unsigned n=av1_coeff_geometry(t).count;
            Av1SignedCoefficients c{t,type,n,std::vector<std::int32_t>(n),{}};
            for(unsigned i=0;i<n;++i)c.values[i]=levels[(i+t+l+mode+p)%levels.size()];
            const auto out=av1_dequantize(s,q,b,p,c);
            check(out.size()==n);
            for(auto v:out)add(h,static_cast<std::uint32_t>(v));
        }
        check(h==hashes[(depth-8)/2]);
    }
}
void boundaries(){
    Av1Sequence s;s.depth=8;s.mono=1;Av1Quantization q;Av1FirstBlock b;
    q.using_qmatrix=1;q.qm_y=0;b.lossless=1;
    Av1SignedCoefficients c{0,0,1,std::vector<std::int32_t>(16),{}};
    c.values[0]=-3;
    auto v=av1_dequantize(s,q,b,0,c);check(v[0]==-12);
    auto d=av1_dequant_params(s,q,b,0,0,0);check(d.qindex==0&&d.dc==4&&d.ac==4&&d.matrix_level==15);
    c.values[0]=0;c.eob=0;v=av1_dequantize(s,q,b,0,c);check(v==c.values);
    reject([&]{(void)av1_quant_step(9,true,0);});
    reject([&]{(void)av1_qmatrix_weight(16,0,0,0);});
    reject([&]{(void)av1_qmatrix_weight(0,3,0,0);});
    reject([&]{(void)av1_qmatrix_weight(0,0,0,16);});
    reject([&]{(void)av1_dequantize(s,q,b,1,c);});
    c.eob=17;reject([&]{(void)av1_dequantize(s,q,b,0,c);});
    c.eob=1;c.values[0]=1048576;reject([&]{(void)av1_dequantize(s,q,b,0,c);});
    c.values[0]=0;c.values.pop_back();reject([&]{(void)av1_dequantize(s,q,b,0,c);});
    q.y_dc=64;reject([&]{(void)av1_dequant_params(s,q,b,0,0,0);});
    q.y_dc=0;b.segment=8;reject([&]{(void)av1_dequant_params(s,q,b,0,0,0);});
}
}
int main(){try{tables();vectors();boundaries();
    std::cout<<"AV1 dequant: 1536 normative Q values, 357120 matrix requests, 10944 parameter vectors, 4285440 coefficients, all depths/planes/TX sizes PASS\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
