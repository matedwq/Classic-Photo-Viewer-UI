#include "hevc_picture_sao.hpp"
#include <algorithm>
#include <cstdlib>
#include <cstddef>
#include <stdexcept>
namespace cpv {
namespace {
[[noreturn]] void fail(const char* s){throw std::runtime_error(s);}
bool equal(const HevcSaoComponent& a,const HevcSaoComponent& b){
    return a.type==b.type&&a.band==b.band&&a.edge==b.edge&&a.offsets==b.offsets;
}
// Caller has validated the complete immutable plane and every CTU parameter.
// Destination starts as a copy; missing picture-edge neighbours stay unchanged.
// Fuse filtering, output and change counting without per-CTU allocations.
std::uint64_t filter_region(const HevcSamplePlane& p,std::vector<std::uint16_t>& dst,
    unsigned x,unsigned y,unsigned rw,unsigned rh,unsigned depth,const HevcSaoComponent& z){
    const int max=(1<<depth)-1;
    std::uint64_t changed=0;
    if(z.type==1){
        std::array<int,32> offsets{};
        for(unsigned k=0;k<4;++k)offsets[(z.band+k)&31]=z.offsets[k];
        for(unsigned j=y;j<y+rh;++j){
            auto pos=std::size_t(j)*p.width+x;
            const auto* src=p.samples.data()+pos;auto* out=dst.data()+pos;
            for(unsigned i=0;i<rw;++i){
                int v=src[i],q=std::clamp(v+offsets[v>>(depth-5)],0,max);
                out[i]=static_cast<std::uint16_t>(q);changed+=v!=q;
            }
        }
    }else{
        constexpr int dx[]{1,0,1,-1},dy[]{0,1,1,1};
        const auto ax=unsigned(std::abs(dx[z.edge])),ay=unsigned(dy[z.edge]);
        const unsigned x0=std::max(x,ax),x1=std::min(x+rw,p.width-ax);
        const unsigned y0=std::max(y,ay),y1=std::min(y+rh,p.height-ay);
        if(x0>=x1||y0>=y1)return 0;
        const auto delta=std::ptrdiff_t(dy[z.edge])*p.width+dx[z.edge];
        const int offsets[]{z.offsets[0],z.offsets[1],0,z.offsets[2],z.offsets[3]};
        for(unsigned j=y0;j<y1;++j){
            auto pos=std::size_t(j)*p.width+x0;
            const auto* src=p.samples.data()+pos;
            const auto* a=src-delta;const auto* b=src+delta;auto* out=dst.data()+pos;
            for(unsigned i=0;i<x1-x0;++i){
                int v=src[i],av=a[i],bv=b[i];
                int cls=(v>av)-(v<av)+(v>bv)-(v<bv);
                int q=std::clamp(v+offsets[cls+2],0,max);
                out[i]=static_cast<std::uint16_t>(q);changed+=v!=q;
            }
        }
    }
    return changed;
}
}
HevcPictureSaoStats hevc_sao_picture(HevcReconstruction& image,unsigned log,
    bool luma_enabled,bool chroma_enabled,std::span<const HevcFirstCtu> ctus){
    const unsigned w=image.planes[0].width,h=image.planes[0].height,depth=image.bit_depth;
    if(!w||!h||w>30000||h>30000||log<3||log>6||(depth!=8&&depth!=10)||
       image.chroma>1||(!image.chroma&&chroma_enabled)||(image.chroma&&(w%2||h%2)))
        fail("HEVC picture SAO configuration");
    std::uint64_t samples=std::uint64_t(w)*h;
    if(image.chroma)samples+=samples/2;
    if(samples>256ULL*1024*1024)fail("HEVC picture SAO resource limit");
    unsigned side=1u<<log,cols=(w+side-1)/side,rows=(h+side-1)/side,comps=image.chroma?3:1;
    if(ctus.size()!=std::size_t(cols)*rows)fail("HEVC picture SAO CTU count");
    unsigned max=(1u<<depth)-1;int cap=(1<<(depth-5))-1;
    for(unsigned c=0;c<3;++c){
        const auto& p=image.planes[c];unsigned s=c?2:1;
        if(c>=comps){if(p.width||p.height||!p.samples.empty())fail("HEVC picture SAO unexpected plane");continue;}
        if(p.width!=w/s||p.height!=h/s||p.samples.size()!=std::size_t(p.width)*p.height||
           std::any_of(p.samples.begin(),p.samples.end(),[&](auto v){return v>max;}))
            fail("HEVC picture SAO plane");
    }
    HevcPictureSaoStats stats;
    // Validate all resolved parameters, including disabled components and merges.
    for(unsigned cy=0;cy<rows;++cy)for(unsigned cx=0;cx<cols;++cx){
        std::size_t i=std::size_t(cy)*cols+cx;const auto& v=ctus[i];
        if((v.merge_left&&(!cx||v.merge_up))||(v.merge_up&&!cy)||
           ((v.merge_left||v.merge_up)&&!luma_enabled&&!chroma_enabled))
            fail("HEVC picture SAO merge");
        stats.merge_left+=v.merge_left;stats.merge_up+=v.merge_up;
        for(unsigned c=0;c<3;++c){
            const auto& z=v.sao[c];
            if(z.type>2||z.band>31||z.edge>3||
               (z.type&&(c>=comps||!(c?chroma_enabled:luma_enabled))))
                fail("HEVC picture SAO type");
            for(unsigned k=0;k<4;++k){
                int n=z.offsets[k];
                if(n< -cap||n>cap||(!z.type&&n)||(z.type==2&&((k<2&&n<0)||(k>=2&&n>0))))
                    fail("HEVC picture SAO offset");
            }
            if(v.merge_left&&!equal(z,ctus[i-1].sao[c]))fail("HEVC picture SAO left mismatch");
            if(v.merge_up&&!equal(z,ctus[i-cols].sao[c]))fail("HEVC picture SAO up mismatch");
            if(c==2&&comps==3&&(z.type!=v.sao[1].type||
               (z.type==2&&z.edge!=v.sao[1].edge)))fail("HEVC picture SAO chroma type/class");
            if(z.type==1)++stats.band_ctus[c];
            if(z.type==2)++stats.edge_ctus[c];
        }
    }
    // One temporary component plane at a time: no feedback across CTUs;
    // inactive components allocate no second plane.
    for(unsigned c=0;c<comps;++c){
        if(!stats.band_ctus[c]&&!stats.edge_ctus[c])continue;
        auto& p=image.planes[c];auto dst=p.samples;
        const unsigned step=side/(c?2:1);
        for(unsigned cy=0;cy<rows;++cy)for(unsigned cx=0;cx<cols;++cx){
            const auto& z=ctus[std::size_t(cy)*cols+cx].sao[c];
            if(!z.type)continue;
            unsigned x=cx*step,y=cy*step,rw=std::min(step,p.width-x),rh=std::min(step,p.height-y);
            auto& changed=z.type==1?stats.band_changed[c]:stats.edge_changed[c];
            changed+=filter_region(p,dst,x,y,rw,rh,depth,z);
        }
        p.samples.swap(dst);
    }
    return stats;
}
HevcReconstruction reconstruct_hevc_filtered(const HevcPicture& picture,HevcPictureSaoStats* stats){
    std::vector<HevcFirstCtu> ctus;
    const auto& x=picture.sps.core.prefix;
    auto image=reconstruct_hevc_deblocked(picture,nullptr,[&](unsigned ox,unsigned oy,const HevcIntegratedCtu& ctu){
        unsigned side=1u<<x.ctb_log2;
        if(ox%side||oy%side||std::size_t(oy/side)*picture.ctb_width+ox/side!=ctus.size())
            fail("HEVC picture SAO raster order");
        ctus.push_back(ctu.prefix);
    });
    const auto& h=picture.slices.front().header;
    auto result=hevc_sao_picture(image,x.ctb_log2,h.sao_luma,h.sao_chroma,ctus);
    if(stats)*stats=result;
    return image;
}
} // namespace cpv
