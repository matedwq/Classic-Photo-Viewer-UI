#include "av1_intrabc.hpp"
#include <algorithm>
#include <bit>
namespace cpv {
namespace {
bool geometry(const Av1IntrabcGeometry& g) noexcept {
    return g.row_start<g.row_end&&g.col_start<g.col_end&&g.row_end<=16384&&g.col_end<=16384&&
        g.row>=g.row_start&&g.row<g.row_end&&g.col>=g.col_start&&g.col<g.col_end&&
        g.width>=4&&g.height>=4&&g.width<=128&&g.height<=128&&std::has_single_bit(g.width)&&std::has_single_bit(g.height)&&
        std::max(g.width,g.height)<=4*std::min(g.width,g.height);
}
bool integer(Av1Displacement v) noexcept {return v.row%8==0&&v.col%8==0;}
bool in_range(Av1Displacement v) noexcept {return v.row>-16384&&v.row<16384&&v.col>-16384&&v.col<16384;}
bool nonzero(Av1Displacement v) noexcept {return v.row||v.col;}
int component(Av1RangeDecoder& d,Av1IntrabcCdf::Component& c){
    const bool sign=d.symbol(c.sign)!=0;
    const unsigned cls=d.symbol(c.cls);
    unsigned mag=0;
    if(!cls)mag=8*(1+d.symbol(c.class0));
    else{
        unsigned offset=0;
        for(unsigned i=0;i<cls;++i)offset|=d.symbol(c.bits[i])<<i;
        mag=(1u<<(cls+3))+8*(offset+1);
    }
    return sign?-static_cast<int>(mag):static_cast<int>(mag);
}
}
Av1Displacement read_av1_intrabc_difference(Av1RangeDecoder& d,Av1IntrabcCdf& c){
    const unsigned joint=d.symbol(c.joint);
    Av1Displacement out;
    if(joint&2)out.row=component(d,c.component[0]);
    if(joint&1)out.col=component(d,c.component[1]);
    return out;
}
Av1Displacement av1_intrabc_predictor(const Av1IntrabcGeometry& g,Av1Displacement nearest,Av1Displacement near){
    if(!geometry(g)||!integer(nearest)||!integer(near)||!in_range(nearest)||!in_range(near))throw std::runtime_error("AV1 IntraBC predictor context");
    if(nonzero(nearest))return nearest;
    if(nonzero(near))return near;
    const int sb=g.sb128?128:64;
    return g.row-g.row_start<static_cast<unsigned>(sb/4)?Av1Displacement{0,-8*(sb+256)}:Av1Displacement{-8*sb,0};
}
Av1Displacement av1_intrabc_add(Av1Displacement predictor,Av1Displacement difference){
    if(!integer(predictor)||!integer(difference)||!in_range(predictor))throw std::runtime_error("AV1 IntraBC integer vector");
    const auto r=static_cast<std::int64_t>(predictor.row)+difference.row,c=static_cast<std::int64_t>(predictor.col)+difference.col;
    if(r<=-16384||r>=16384||c<=-16384||c>=16384)throw std::runtime_error("AV1 IntraBC vector range");
    return {static_cast<int>(r),static_cast<int>(c)};
}
bool av1_intrabc_valid(const Av1IntrabcGeometry& g,Av1Displacement v) noexcept {
    if(!geometry(g)||!integer(v)||!in_range(v))return false;
    const int top=static_cast<int>(g.row*4)+v.row/8,left=static_cast<int>(g.col*4)+v.col/8;
    const int bottom=top+static_cast<int>(g.height),right=left+static_cast<int>(g.width);
    if(top-(g.has_chroma&&g.sy&&g.height<8?4:0)<static_cast<int>(g.row_start*4)||
       left-(g.has_chroma&&g.sx&&g.width<8?4:0)<static_cast<int>(g.col_start*4)||
       bottom>static_cast<int>(g.row_end*4)||right>static_cast<int>(g.col_end*4))return false;
    const int sb=g.sb128?128:64;
    const int active_row=static_cast<int>(g.row*4)/sb,active_col=static_cast<int>(g.col*4)/64;
    const int src_row=(bottom-1)/sb,src_col=(right-1)/64;
    const int stride=static_cast<int>((g.col_end-g.col_start+15)/16);
    if(src_row*stride+src_col>=active_row*stride+active_col-4)return false;
    return src_row<=active_row&&src_col<active_col-4+(5+int(g.sb128))*(active_row-src_row);
}
}
