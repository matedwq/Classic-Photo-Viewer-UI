#include "hevc_dequant.hpp"
#include <iostream>
#include <stdexcept>
namespace {
using namespace cpv;
HevcIntegratedCu leaf(unsigned x,unsigned y,unsigned log,unsigned qx,unsigned qy,bool coded,int delta,bool residual=true){
    HevcIntegratedCu c;c.syntax.x=x;c.syntax.y=y;c.syntax.log2_size=log;
    HevcIntegratedTu t;t.syntax.x=x;t.syntax.y=y;t.syntax.log2_size=log;
    t.syntax.qp_read=coded;t.syntax.qp_delta=delta;t.qg_x=qx;t.qg_y=qy;
    if(residual){
        t.syntax.y_cbf=true;HevcResidual z;z.last.component=0;z.last.log2_size=log;
        z.coefficients.resize(1u<<(2*log));z.coefficients[0]=1;t.residual[0]=std::move(z);
    }
    c.tus.push_back(std::move(t));return c;
}
void expect_qgs(unsigned depth){
    // Explicit 16x16 QGs inside 32x32 CTU, 8x8 CUs.
    // QG 0 starts with a zero-CBF CU; first coded CU carries delta.
    HevcQpState state({20,0,0,depth,5,3,1,true});
    HevcIntegratedCtu c;
    for(unsigned q=0;q<4;++q){
        unsigned x=q%2*16,y=q/2*16;
        for(unsigned i=0;i<4;++i){
            bool zero=q==0&&i==0;
            bool read=q==0?i==1:q!=2&&i==0;
            int delta=q==0?4:q==1?-6:q==3?3:0;
            c.cus.push_back(leaf(x+i%2*8,y+i/2*8,3,x,y,read,read?delta:0,!zero));
        }
    }
    // QG0=24; QG1=18; QG2=(18+24+1)/2=21; QG3=(21+18+1)/2+3=23.
    std::vector<int> want={24,24,24,18,18,18,18,21,21,21,21,23,23,23,23};
    unsigned index=0;
    state.consume(0,0,c,[&](const HevcDequantBlock& v){
        if(index>=want.size()||v.luma_qp!=want[index++]||v.effective_qp!=unsigned(v.luma_qp+6*(int(depth)-8)))
            throw std::runtime_error("HEVC QG analytic mismatch");
    });
    if(index!=want.size())throw std::runtime_error("HEVC QG missing block");
    HevcIntegratedCtu next;next.cus.push_back(leaf(0,0,5,0,0,true,-2));
    unsigned seen=0;
    state.consume(32,0,next,[&](const HevcDequantBlock& v){
        if(v.x!=32||v.y||v.luma_qp!=21)throw std::runtime_error("HEVC QP CTU carry");
        ++seen;
    });
    if(seen!=1)throw std::runtime_error("HEVC QP CTU count");
}
}
int main(){try{
    using namespace cpv;unsigned n=0;
    for(unsigned d:{8u,10u}){
        int off=6*(int(d)-8);
        for(int p=-off;p<=51;++p)for(int v=-(26+off/2);v<=25+off/2;++v){
            int q=p+v;while(q>51)q-=52+off;while(q< -off)q+=52+off;
            if(hevc_qp_delta(p,v,d)!=q)return 1;++n;
        }
    }
    if(hevc_effective_qp(30,8,1,0)!=29||hevc_effective_qp(51,10,2,12)!=63||
       hevc_inverse_quant(1,0,2,8)!=20||hevc_inverse_quant(-1,0,2,8)!=-20||
       hevc_inverse_quant(32767,63,2,10)!=32767||hevc_inverse_quant(-32768,63,2,10)!=-32768)return 1;
    unsigned chroma=0;
    constexpr int map[]={29,30,31,32,33,33,34,34,35,35,36,36,37,37};
    for(unsigned depth:{8u,10u}){
        int off=6*(int(depth)-8);
        for(int qp=-off;qp<=51;++qp)for(int delta=-24;delta<=24;++delta)
            for(unsigned comp:{1u,2u}){
                int q=qp+delta;if(q< -off)q=-off;if(q>57)q=57;
                int want=q<30?q:q<44?map[q-30]:q-6;
                if(hevc_effective_qp(qp,depth,comp,delta)!=want+off)return 1;
                ++chroma;
            }
        expect_qgs(depth);
    }
    std::cout<<"HEVC chroma QP "<<chroma<<" exact checks; 32 analytic QG/CTU blocks PASS\n";
    std::cout<<"HEVC QP wrap "<<n<<" exact checks PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
