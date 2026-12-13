#include "av1_restoration.hpp"
#include <algorithm>
#include <bit>
namespace cpv {
namespace {
unsigned ns(Av1RangeDecoder& d,unsigned n){
    if(!n||n>128)throw std::runtime_error("AV1 restoration ns range");
    const auto w=static_cast<unsigned>(std::bit_width(n)),m=(1u<<w)-n,v=d.literal(w-1);
    return v<m?v:2*v-m+d.boolean();
}
unsigned subexp(Av1RangeDecoder& d,unsigned n,unsigned k){
    unsigned offset=0;
    for(unsigned i=0;i<8;++i){
        const unsigned bits=i?k+i-1:k,a=1u<<bits;
        if(n<=offset+3*a)return offset+ns(d,n-offset);
        if(!d.boolean())return offset+d.literal(bits);
        offset+=a;
    }
    throw std::runtime_error("AV1 restoration subexp bounds");
}
unsigned recenter(unsigned r,unsigned v){return v>2*r?v:v&1?r-(v+1)/2:r+v/2;}
int signed_ref(Av1RangeDecoder& d,int lo,int hi,unsigned k,int ref){
    if(ref<lo||ref>=hi)throw std::runtime_error("AV1 restoration reference bounds");
    const unsigned n=static_cast<unsigned>(hi-lo),r=static_cast<unsigned>(ref-lo),v=subexp(d,n,k);
    const unsigned x=2*r<=n?recenter(r,v):n-1-recenter(n-1-r,v);
    if(x>=n)throw std::runtime_error("AV1 restoration coefficient bounds");
    return lo+static_cast<int>(x);
}
unsigned ceildiv(unsigned x,unsigned y){return (x+y-1)/y;}
}
Av1RestorationState::Av1RestorationState(){
    for(auto& p:ref_wiener_)p={3,-7,15,3,-7,15};
    for(auto& p:ref_sgr_)p={-32,31};
}
Av1RestorationUnit Av1RestorationState::read_unit(Av1RangeDecoder& d,unsigned wire,unsigned plane,unsigned row,unsigned col){
    if(plane>2||wire<1||wire>3||row>2048||col>2048)throw std::runtime_error("AV1 restoration unit context");
    Av1RestorationUnit u;u.plane=plane;u.row=row;u.col=col;
    u.type=wire==1?d.symbol(switchable_):wire==2?d.symbol(wiener_):2*d.symbol(sgr_);
    if(u.type==1){
        constexpr int lo[]{-5,-23,-17},hi[]{11,9,47};
        for(unsigned pass=0;pass<2;++pass)for(unsigned j=plane?1:0;j<3;++j){
            const auto index=pass*3+j;
            u.wiener[index]=ref_wiener_[plane][index]=signed_ref(d,lo[j],hi[j],j+1,ref_wiener_[plane][index]);
        }
    }else if(u.type==2){
        u.sgr_set=d.literal(4);
        constexpr int lo[]{-96,-32},hi[]{32,96};
        for(unsigned i=0;i<2;++i){
            const bool active=i?u.sgr_set<14:u.sgr_set<10||u.sgr_set>=14;
            const int v=active?signed_ref(d,lo[i],hi[i],4,ref_sgr_[plane][i]):
                i?std::clamp(128-ref_sgr_[plane][0],lo[i],hi[i]-1):0;
            u.sgr[i]=ref_sgr_[plane][i]=v;
        }
    }
    return u;
}
std::vector<Av1RestorationUnit> read_av1_restoration(Av1RangeDecoder& d,Av1RestorationState& state,const Av1Sequence& s,const Av1FramePrefix& f,const Av1FilterHeader& h,unsigned r,unsigned c){
    if(s.sb128>1||s.mono>1||s.sx>1||s.sy>1||!f.height||!f.upscaled_width||
       f.height>65536||f.upscaled_width>65536||!f.mi_rows||!f.mi_cols||
       r>=f.mi_rows||c>=f.mi_cols||f.mi_rows>16384||f.mi_cols>16384||
       f.superres_denom<8||f.superres_denom>16)throw std::runtime_error("AV1 restoration geometry");
    const unsigned sb=s.sb128?32:16;
    if(r%sb||c%sb)throw std::runtime_error("AV1 restoration SB alignment");
    std::vector<Av1RestorationUnit> out;
    if(f.intrabc)return out;
    for(unsigned plane=0;plane<(s.mono?1u:3u);++plane){
        const unsigned wire=h.restoration_type[plane],unit=h.restoration_size[plane];
        if(!wire)continue;
        if(wire>3||(unit!=32&&unit!=64&&unit!=128&&unit!=256))throw std::runtime_error("AV1 restoration unit size");
        const unsigned sx=plane?s.sx:0,sy=plane?s.sy:0;
        const unsigned w=(f.upscaled_width+sx)>>sx,ht=(f.height+sy)>>sy;
        const unsigned ur=std::max(1u,(ht+unit/2)/unit),uc=std::max(1u,(w+unit/2)/unit);
        const unsigned step_y=4u>>sy,step_x=(4u>>sx)*(f.use_superres?f.superres_denom:8),den=unit*8;
        for(unsigned y=ceildiv(r*step_y,unit);y<std::min(ur,ceildiv((r+sb)*step_y,unit));++y)
            for(unsigned x=ceildiv(c*step_x,den);x<std::min(uc,ceildiv((c+sb)*step_x,den));++x){
                if(out.size()>=96)throw std::runtime_error("AV1 restoration SB unit budget");
                out.push_back(state.read_unit(d,wire,plane,y,x));
            }
    }
    return out;
}
}
