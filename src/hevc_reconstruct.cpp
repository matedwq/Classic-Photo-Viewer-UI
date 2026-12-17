#include "hevc_reconstruct.hpp"
#include "hevc_picture_deblock.hpp"
#include "hevc_substreams.hpp"
#include "hevc_intra_prediction.hpp"
#include <algorithm>
#include <stdexcept>
namespace cpv {
namespace {
constexpr std::uint16_t unavailable=65535;
constexpr std::uint64_t max_plane_samples=256ULL*1024*1024;
int sample_at(const HevcSamplePlane& p,int x,int y){
    if(x<0||y<0||unsigned(x)>=p.width||unsigned(y)>=p.height)return -1;
    auto v=p.samples[std::size_t(y)*p.width+unsigned(x)];
    return v==unavailable?-1:int(v);
}
}
std::vector<int> hevc_add_residual(std::span<const int> pred,std::span<const int> residual,unsigned depth){
    if((depth!=8&&depth!=10)||pred.empty()||pred.size()>1024||
       (!residual.empty()&&residual.size()!=pred.size()))
        throw std::runtime_error("HEVC reconstruction block input");
    const int maximum=(1<<depth)-1;
    std::vector<int> out;out.reserve(pred.size());
    for(std::size_t i=0;i<pred.size();++i){
        int d=residual.empty()?0:residual[i];
        if(pred[i]<0||pred[i]>maximum||d< -32768||d>32767)
            throw std::runtime_error("HEVC reconstruction sample range");
        out.push_back(std::clamp(pred[i]+d,0,maximum));
    }
    return out;
}
HevcReconstruction reconstruct_hevc_picture(const HevcPicture& p,const HevcReconstructedConsumer& consume,HevcDeblockMap* deblock,const HevcCtuConsumer& consume_ctu){
    if(!inspect_hevc_scope(p).initial_candidate()||p.slices.size()!=1)
        throw std::runtime_error("HEVC reconstruction scope");
    const auto& x=p.sps.core.prefix;const auto& h=p.slices.front().header;
    if(!x.width||!x.height||x.width>30000||x.height>30000||
       x.chroma>1||(x.luma_depth!=8&&x.luma_depth!=10)||
       (x.chroma&&(x.chroma_depth!=x.luma_depth||x.width%2||x.height%2)))
        throw std::runtime_error("HEVC reconstruction geometry");
    std::uint64_t count=std::uint64_t(x.width)*x.height;
    if(x.chroma)count+=count/2;
    if(count>max_plane_samples)throw std::runtime_error("HEVC reconstruction resource limit");
    HevcReconstruction out;out.bit_depth=x.luma_depth;out.chroma=x.chroma;
    for(unsigned c=0;c<(x.chroma?3u:1u);++c){
        auto& plane=out.planes[c];unsigned scale=c?2:1;
        plane.width=x.width/scale;plane.height=x.height/scale;
        plane.samples.assign(std::size_t(plane.width)*plane.height,unavailable);
    }
    if(deblock)*deblock=HevcDeblockMap(x.width,x.height,x.luma_depth);
    const auto weights=hevc_intra_weights(p);
    HevcQpState qp({h.qp,p.pps.cb_offset+h.cb_delta,p.pps.cr_offset+h.cr_delta,x.luma_depth,
                       x.ctb_log2,x.min_cb_log2,p.pps.qp_delta_depth,p.pps.cu_qp_delta,p.pps.wpp,
                       p.sps.core.scaling_enabled?&weights:nullptr});
    out.syntax=inspect_hevc_integrated_slice(p,[&](unsigned ox,unsigned oy,const HevcIntegratedCtu& ctu){
        if(consume_ctu)consume_ctu(ox,oy,ctu);
        // Reuse the qualified QP engine once per CTU, then consume its output
        // in exactly the TU/component order used by reconstruction.
        std::vector<HevcDequantBlock> dequant;
        dequant.reserve(ctu.coded_blocks);
        qp.consume(ox,oy,ctu,[&](const HevcDequantBlock& z){dequant.push_back(z);},
            [&](unsigned px,unsigned py,unsigned log,int q){if(deblock)deblock->set_cu_qp(px,py,log,q);});
        std::size_t cursor=0;
        for(const auto& cu:ctu.cus)for(const auto& tu:cu.tus){
            if(deblock)deblock->mark_tu(ox+tu.syntax.x,oy+tu.syntax.y,tu.syntax.log2_size);
            for(unsigned c=0;c<(x.chroma?3u:1u);++c){
                const auto& t=tu.syntax;
                unsigned log=c?t.chroma_log2:t.log2_size;
                if(c&&!log)continue; // Chroma for four 4x4 luma TUs belongs to last TU.
                if(log<2||log>5)throw std::runtime_error("HEVC reconstruction transform size");
                unsigned n=1u<<log,scale=c?2:1;
                unsigned px=ox/scale+(c?t.chroma_x:t.x),py=oy/scale+(c?t.chroma_y:t.y);
                auto& plane=out.planes[c];
                if(px+n>plane.width||py+n>plane.height)throw std::runtime_error("HEVC reconstruction block bounds");
                unsigned mode=c?tu.chroma_mode:tu.luma_mode;
                std::array<int,64> topStorage,leftStorage;
                auto top=std::span(topStorage).first(2*n),left=std::span(leftStorage).first(2*n);
                for(unsigned i=0;i<2*n;++i){
                    top[i]=sample_at(plane,int(px+i),int(py)-1);
                    left[i]=sample_at(plane,int(px)-1,int(py+i));
                }
                int corner=sample_at(plane,int(px)-1,int(py)-1);
                auto refs=hevc_prepare_intra_references(log,x.luma_depth,c,mode,
                    p.sps.core.strong_smoothing,bool(p.sps.range_flags&8u),corner,top,left);
                auto prediction=hevc_intra_predict(log,x.luma_depth,c,mode,refs.corner,refs.top,refs.left);
                bool coded=tu.residual[c].has_value();
                std::vector<int> residual;
                if(coded){
                    if(cursor>=dequant.size())throw std::runtime_error("HEVC missing dequant block");
                    const auto& z=dequant[cursor++];
                    if(z.component!=c||z.x!=px*scale||z.y!=py*scale||z.log2_size!=log)
                        throw std::runtime_error("HEVC dequant reconstruction order");
                    residual=hevc_inverse_transform(z.coefficients,log,x.luma_depth,c==0&&log==2);
                    ++out.coded_blocks;
                }
                auto pixels=hevc_add_residual(prediction,residual,x.luma_depth);
                for(unsigned j=0;j<n;++j)for(unsigned i=0;i<n;++i){
                    auto& dst=plane.samples[std::size_t(py+j)*plane.width+px+i];
                    if(dst!=unavailable)throw std::runtime_error("HEVC reconstructed sample overlap");
                    dst=static_cast<std::uint16_t>(pixels[j*n+i]);
                }
                ++out.blocks;out.samples+=pixels.size();
                if(consume)consume({c,px*scale,py*scale,log,mode,coded,std::move(refs),
                    std::move(prediction),std::move(pixels)});
            }
        }
        if(cursor!=dequant.size())throw std::runtime_error("HEVC unused dequant block");
    });
    if(out.samples!=count||out.coded_blocks!=out.syntax.coded_blocks)
        throw std::runtime_error("HEVC reconstruction coverage");
    for(const auto& plane:out.planes)
        if(std::find(plane.samples.begin(),plane.samples.end(),unavailable)!=plane.samples.end())
            throw std::runtime_error("HEVC incomplete sample plane");
    return out;
}
} // namespace cpv
