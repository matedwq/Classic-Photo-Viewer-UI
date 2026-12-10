#include "hevc_dequant.hpp"
#include <iostream>
#include <stdexcept>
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
    std::cout<<"HEVC QP wrap "<<n<<" exact checks PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
