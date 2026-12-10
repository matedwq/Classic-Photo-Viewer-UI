#include "webp_vp8.hpp"
#include <iostream>
#include <stdexcept>
void req(bool b,const char* msg){if(!b)throw std::runtime_error(msg);}
int main(){try{
    cpv::Vp8TransformBlock b{};
    for(int dc:{-17,-8,-4,-1,0,1,4,8,17,1024}){
        b[0]=dc;auto d=cpv::vp8_inverse_dct(b);auto w=cpv::vp8_inverse_wht(b);
        for(auto v:d)req(v==((dc+4)>>3),"DCT DC");
        for(auto v:w)req(v==((dc+3)>>3),"WHT DC");
    }
    std::array<std::uint8_t,8> t{10,20,30,40,50,60,70,80};
    std::array<std::uint8_t,4> l{90,100,110,120};
    auto p=cpv::vp8_predict4(0,t,l,35);for(auto v:p)req(v==65,"DC predictor");
    p=cpv::vp8_predict4(1,t,l,35);req(p[0]==65&&p[15]==125,"TM predictor");
    p=cpv::vp8_predict4(4,t,l,35);req(p[0]==20&&p[15]==78,"LD predictor");
    p=cpv::vp8_predict4(9,t,l,35);req(p[0]==95&&p[15]==120,"HU predictor");
    cpv::Vp8ResidualFrame f;f.modes.header.width=17;f.modes.header.height=19;f.modes.mb_width=2;f.modes.mb_height=2;
    f.modes.macroblocks.resize(4);f.residuals.resize(4);
    for(auto& q:f.quant)q=cpv::vp8_quant_matrix(f.modes.header,0);
    for(auto& r:f.residuals)r.has_y2=true;
    auto yuv=cpv::reconstruct_vp8(f);
    for(auto* q:{&yuv.y,&yuv.u,&yuv.v})for(auto v:q->pixels)req(v==128,"zero residual frame");
    req(yuv.y.width==17&&yuv.y.height==19&&yuv.u.width==9&&yuv.u.height==10,"odd dimensions");
    std::cout<<"Native VP8 reconstruction: inverse DC, predictor edges and odd padded frame PASS\n";return 0;
}catch(const std::exception& ex){std::cerr<<ex.what()<<'\n';return 1;}}
