#include "av1_tile_prefix.hpp"
#include <algorithm>
namespace cpv {
Av1TilePrefixReader::Av1TilePrefixReader(Av1RangeDecoder& d,const Av1Sequence& s,const Av1FramePrefix& f,const Av1Quantization& q,const Av1FilterHeader& h,unsigned r0,unsigned r1,unsigned c0,unsigned c1):
    d_(d),s_(s),f_(f),h_(h),r0_(r0),c0_(c0),sb_(s.sb128?32:16),sr_(r0),
    walker_(r0,r1,c0,c1,s.sb128!=0),blocks_(s,f,q,h,r0,r1,c0,c1),
    above_(c1-c0),left_(sb_){}
bool Av1TilePrefixReader::next(const ResidualReader& residual,const RestorationVisitor& observe){
    if(!residual)throw std::runtime_error("AV1 tile requires residual reader");
    return walker_.next(d_,[&](unsigned r,unsigned c){
        if(c==c0_){std::fill(left_.begin(),left_.end(),Edge{});sr_=r;}
        blocks_.begin_sb(r,c);
        auto units=read_av1_restoration(d_,restoration_,s_,f_,h_,r,c);
        if(observe)observe(r,c,units);
    },[&](const Av1PartitionLeaf& l){
        const unsigned r=l.row,c=l.col;
        const Edge a=r==r0_?Edge{}:above_[c-c0_],b=c==c0_?Edge{}:left_[r-sr_];
        if((r!=r0_&&(a.mode<0||a.end!=r))||(c!=c0_&&(b.mode<0||b.end!=c)))
            throw std::runtime_error("AV1 missing tile prediction neighbor");
        Av1LeafPrefix p;p.geometry=l;
        p.block=blocks_.read(d_,l);
        p.modes=read_av1_intra_modes(d_,modes_,s_,f_,p.block,r,c,a.mode,b.mode);
        if(p.modes.use_intrabc)throw Av1FrameUnsupported("AV1 active IntraBC tile prefix");
        std::array<unsigned,8> ay{},au{},by{},bu{};
        std::copy_n(a.y.begin(),a.ny,ay.begin());std::copy_n(a.u.begin(),a.nu,au.begin());
        std::copy_n(b.y.begin(),b.ny,by.begin());std::copy_n(b.u.begin(),b.nu,bu.begin());
        const Av1PaletteNeighbors nb{std::span<const unsigned>(ay).first(a.ny),std::span<const unsigned>(by).first(b.ny),std::span<const unsigned>(au).first(a.nu),std::span<const unsigned>(bu).first(b.nu)};
        p.tools=read_av1_intra_tools(d_,tools_,s_,f_,p.block,p.modes,r,nb);
        p.maps=read_av1_palette_maps(d_,maps_,s_,f_,p.block,p.tools,r,c);
        p.tx=read_av1_intra_tx_size(d_,tx_,p.block,h_,p.maps,a.tx,b.tx);
        // Never advance to the next partition before the caller consumes residual syntax.
        residual(d_,p);
        Edge e;e.mode=p.modes.y_mode;e.ny=static_cast<unsigned>(p.tools.y.size());e.nu=static_cast<unsigned>(p.tools.u.size());
        if(e.ny>8||e.nu>8||e.mode<0||e.mode>12||p.tx.deferred_intrabc)throw std::runtime_error("AV1 tile prefix output");
        std::copy(p.tools.y.begin(),p.tools.y.end(),e.y.begin());std::copy(p.tools.u.begin(),p.tools.u.end(),e.u.begin());
        e.end=r+l.visible_height;e.tx=p.tx.width;
        std::fill_n(above_.begin()+c-c0_,l.visible_width,e);
        e.end=c+l.visible_width;e.tx=p.tx.height;
        std::fill_n(left_.begin()+r-sr_,l.visible_height,e);
    });
}
}
