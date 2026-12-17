#include "hevc_integrated.hpp"
#include "hevc_substreams.hpp"
#include <algorithm>
#include <stdexcept>
#include <string>
namespace cpv {
std::array<unsigned,2> hevc_qg_origin(unsigned x,unsigned y,unsigned ctb,unsigned dep,unsigned min){
    if(min<3||ctb>6||min>ctb||dep>ctb-min||x>=(1u<<ctb)||y>=(1u<<ctb))
        throw std::runtime_error("HEVC QG geometry");
    unsigned log=ctb-dep;
    return {(x>>log)<<log,(y>>log)<<log};
}
namespace {
struct SliceContexts {
    HevcIntraContexts c;HevcTransformContexts t;HevcLastContexts l;HevcSignificanceContexts s;HevcLevelContexts levels;
    explicit SliceContexts(int qp):c(init_hevc_intra_contexts(qp)),t(init_hevc_transform_contexts(qp)),
        l(init_hevc_last_contexts(qp)),s(init_hevc_significance_contexts(qp)),levels(init_hevc_level_contexts(qp)){}
};
struct Border {HevcFirstCtu prefix;HevcCuBoundary boundary;};
HevcIntegratedCtu read_ctu(HevcCabac& a,SliceContexts& ctx,const HevcIntegratedConfig& cfg,
    const Border* left,const Border* above){
    const auto& x=cfg.ctu;const auto& tcfg=cfg.transform;
    if(x.chroma!=tcfg.chroma||x.luma_depth!=tcfg.bit_depth||(!tcfg.qp_delta_enabled&&cfg.qp_delta_depth))
        throw std::runtime_error("HEVC integrated config");
    (void)hevc_qg_origin(0,0,x.ctb_log2,cfg.qp_delta_depth,x.min_cb_log2);
    auto& c=ctx.c;auto& t=ctx.t;auto& l=ctx.l;auto& s=ctx.s;auto& levels=ctx.levels;
    auto deeper=[](unsigned d){return d!=255&&d>0;};
    unsigned root_context=unsigned(left&&deeper(left->boundary.right_depth[0]))+
                          unsigned(above&&deeper(above->boundary.bottom_depth[0]));
    HevcIntegratedCtu out;out.prefix=read_hevc_ctu_prefix(a,c,x,left?&left->prefix:nullptr,
        above?&above->prefix:nullptr,root_context);
    HevcQpDeltaState qp;std::array<unsigned,2> current{64,64};
    std::array<bool,64> seen_qg{};std::array<unsigned char,256> cover_y{},cover_c{};
    const unsigned side=1u<<x.ctb_log2,w=std::min(x.width,side),h=std::min(x.height,side);
    auto cover=[&](auto& grid,unsigned px,unsigned py,unsigned log,unsigned maxw,unsigned maxh){
        unsigned n=1u<<log;
        if(px%4||py%4||px+n>maxw||py+n>maxh)throw std::runtime_error("HEVC integrated block geometry");
        for(unsigned j=py;j<py+n;j+=4)for(unsigned i=px;i<px+n;i+=4)
            if(grid[j/4*16+i/4]++)throw std::runtime_error("HEVC integrated overlapping blocks");
    };
    bool complete=read_hevc_cu_tree(a,c,x,out.prefix,left?&left->boundary:nullptr,
        above?&above->boundary:nullptr,out.boundary,[&](const HevcIntraCu& cu,HevcCabac&,HevcIntraContexts&){
        HevcIntegratedCu record;record.syntax=cu;
        auto origin=hevc_qg_origin(cu.x,cu.y,x.ctb_log2,cfg.qp_delta_depth,x.min_cb_log2);
        if(origin!=current){
            unsigned k=origin[1]/8*8+origin[0]/8;
            if(seen_qg[k])throw std::runtime_error("HEVC QG revisited");
            seen_qg[k]=true;current=origin;qp={};++out.qg_count;
        }
        bool ok=read_hevc_transform_tree(a,t,tcfg,cu,qp,[&](const HevcTu& tu,HevcCabac&){
            HevcIntegratedTu u;u.syntax=tu;u.qg_x=current[0];u.qg_y=current[1];u.chroma_mode=cu.chroma_mode;
            unsigned pu=0;if(cu.nxn){unsigned half=1u<<(cu.log2_size-1);pu=unsigned(tu.x-cu.x>=half)+2*unsigned(tu.y-cu.y>=half);}
            u.luma_mode=cu.luma[pu];out.qp_reads+=unsigned(tu.qp_read);
            cover(cover_y,tu.x,tu.y,tu.log2_size,w,h);
            if(tu.chroma_log2)cover(cover_c,tu.chroma_x,tu.chroma_y,tu.chroma_log2,w/2,h/2);
            auto decode=[&](unsigned component,unsigned log,unsigned mode){
                auto z=read_hevc_residual(a,l,s,levels,log,component,hevc_intra_scan_420(log,mode,component),cfg.sign_hiding);
                ++out.coded_blocks;out.nonzero+=z.nonzero;u.residual[component]=std::move(z);
            };
            if(tu.y_cbf)decode(0,tu.log2_size,u.luma_mode);
            if(tu.cb_cbf)decode(1,tu.chroma_log2,u.chroma_mode);
            if(tu.cr_cbf)decode(2,tu.chroma_log2,u.chroma_mode);
            record.tus.push_back(std::move(u));return true;
        });
        if(!ok||record.tus.empty())throw std::runtime_error("HEVC incomplete CU");
        out.cus.push_back(std::move(record));return true;
    });
    if(!complete||out.cus.empty()||out.qp_reads>out.qg_count)throw std::runtime_error("HEVC incomplete CTU");
    for(unsigned j=0;j<h;j+=4)for(unsigned i=0;i<w;i+=4)
        if(cover_y[j/4*16+i/4]!=1)throw std::runtime_error("HEVC incomplete luma coverage");
    if(x.chroma)for(unsigned j=0;j<h/2;j+=4)for(unsigned i=0;i<w/2;i+=4)
        if(cover_c[j/4*16+i/4]!=1)throw std::runtime_error("HEVC incomplete chroma coverage");
    out.bits=a.bits_read();out.end_slice=a.terminate();
    if(out.end_slice!=cfg.expect_end)throw std::runtime_error("HEVC CTU end_of_slice_segment_flag mismatch: expected="+
            std::to_string(cfg.expect_end)+" actual="+std::to_string(out.end_slice)+" bits="+std::to_string(out.bits)+
            " CUs="+std::to_string(out.cus.size())+" residuals="+std::to_string(out.coded_blocks)+
            " nonzero="+std::to_string(out.nonzero));
    return out;
}
}
HevcIntegratedCtu read_hevc_integrated_first_ctu(HevcCabac& a,int slice_qp,const HevcIntegratedConfig& cfg){
    SliceContexts ctx(slice_qp);return read_ctu(a,ctx,cfg,nullptr,nullptr);
}
static HevcSliceSummary decode_rows(HevcCabac& a,int qp,const HevcIntegratedConfig& cfg,
    const HevcCtuConsumer& consume,std::span<const HevcSubstream> streams,
    std::span<const std::uint8_t> rbsp){
    const auto& x=cfg.ctu;
    if(!x.width||!x.height||x.width>30000||x.height>30000||x.ctb_log2<3||x.ctb_log2>6)
        throw std::runtime_error("HEVC slice geometry");
    unsigned side=1u<<x.ctb_log2,cols=(x.width+side-1)/side,rows=(x.height+side-1)/side;
    const bool wpp=!streams.empty();
    if(wpp&&streams.size()!=rows)throw std::runtime_error("HEVC WPP row count");
    SliceContexts ctx(qp),sync(qp);std::vector<Border> row(cols);HevcSliceSummary sum;
    for(unsigned cy=0;cy<rows;++cy)for(unsigned cx=0;cx<cols;++cx){
        if(wpp&&cy&&cx==0){
            const auto& part=streams[cy];
            a=HevcCabac(rbsp.subspan(part.rbsp_offset,part.rbsp_size));
            // Only the probability contexts cross rows. The arithmetic engine
            // restarts. A single-column picture has no upper-right CTU.
            ctx=cols>1?sync:SliceContexts(qp);
        }
        HevcIntegratedConfig local=cfg;local.ctu.width=std::min(side,x.width-cx*side);
        local.ctu.height=std::min(side,x.height-cy*side);
        local.expect_end=cy+1==rows&&cx+1==cols;
        HevcIntegratedCtu v;
        try{v=read_ctu(a,ctx,local,cx?&row[cx-1]:nullptr,cy?&row[cx]:nullptr);}
        catch(const std::exception& e){throw std::runtime_error("CTU "+std::to_string(cx)+","+std::to_string(cy)+": "+e.what());}
        if(wpp&&cx==1)sync=ctx;
        if(wpp&&cx+1==cols&&cy+1<rows){
            if(!a.terminate()||(a.bits_read()+7)/8!=streams[cy].rbsp_size)
                throw std::runtime_error("HEVC WPP end_of_subset_one_bit");
            sum.bits+=a.bits_read();
        }
        ++sum.ctus;sum.end_flags+=unsigned(v.end_slice);sum.sao_left+=unsigned(v.prefix.merge_left);
        sum.sao_up+=unsigned(v.prefix.merge_up);sum.cus+=v.cus.size();sum.qgs+=v.qg_count;
        sum.qp_reads+=v.qp_reads;sum.coded_blocks+=v.coded_blocks;sum.nonzero+=v.nonzero;
        for(const auto& c:v.cus)sum.tus+=c.tus.size();
        if(consume)consume(cx*side,cy*side,v);
        row[cx]={v.prefix,v.boundary};
    }
    sum.bits+=a.bits_read();
    if(!a.finished()||sum.ctus!=cols*rows||sum.end_flags!=1)throw std::runtime_error("HEVC slice termination");
    return sum;
}
HevcSliceSummary read_hevc_integrated_slice(HevcCabac& a,int qp,const HevcIntegratedConfig& cfg,
    const HevcCtuConsumer& consume){
    return decode_rows(a,qp,cfg,consume,{},{});
}
namespace {
HevcIntegratedConfig picture_config(const HevcPicture& p){
    const auto& h=p.slices.front().header;const auto& x=p.sps.core.prefix;
    return {{x.width,x.height,x.min_cb_log2,x.ctb_log2,x.chroma,x.luma_depth,x.chroma_depth,h.sao_luma,h.sao_chroma},
        {x.min_tb_log2,x.max_tb_log2,x.intra_depth,x.chroma,x.luma_depth,p.pps.cu_qp_delta},
        p.pps.qp_delta_depth,p.pps.sign_hiding,p.ctb_width==1&&p.ctb_height==1};
}
}
HevcIntegratedCtu inspect_hevc_integrated_first_ctu(const HevcPicture& p){
    if(!inspect_hevc_scope(p).initial_candidate()||p.slices.size()!=1)throw std::runtime_error("HEVC integrated scope");
    const auto& s=p.slices.front();const auto& h=s.header;const auto& x=p.sps.core.prefix;
    if(!h.first||h.address||h.type!=2||s.first_ctb_ts||(!p.sps.core.sao&&(h.sao_luma||h.sao_chroma)))
        throw std::runtime_error("HEVC integrated slice");
    auto sub=map_hevc_substreams(s.nal,h);if(sub.size()!=1)throw std::runtime_error("HEVC integrated subset");
    HevcCabac a(std::span<const std::uint8_t>(s.nal.rbsp).subspan(sub[0].rbsp_offset,sub[0].rbsp_size));
    return read_hevc_integrated_first_ctu(a,h.qp,picture_config(p));
}
HevcSliceSummary inspect_hevc_integrated_slice(const HevcPicture& p,const HevcCtuConsumer& consume){
    if(!inspect_hevc_scope(p).initial_candidate()||p.slices.size()!=1)throw std::runtime_error("HEVC slice scope");
    const auto& s=p.slices.front();const auto& h=s.header;
    if(!h.first||h.address||h.type!=2||s.first_ctb_ts||(!p.sps.core.sao&&(h.sao_luma||h.sao_chroma)))
        throw std::runtime_error("HEVC integrated slice header");
    auto sub=map_hevc_substreams(s.nal,h);if(!p.pps.wpp&&sub.size()!=1)throw std::runtime_error("HEVC slice subset");
    HevcCabac a(std::span<const std::uint8_t>(s.nal.rbsp).subspan(sub[0].rbsp_offset,sub[0].rbsp_size));
    if(p.pps.wpp)return decode_rows(a,h.qp,picture_config(p),consume,sub,s.nal.rbsp);
    return read_hevc_integrated_slice(a,h.qp,picture_config(p),consume);
}
}
