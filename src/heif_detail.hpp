#pragma once
#include "heif_alpha.hpp"
#include "photo_detail.hpp"
#include <algorithm>

namespace cpv {
// Only attached after successful decoding of the complete, half-size SDR
// grid. Keep the typed graph alive for the plan's borrowed colour properties.
class HeifGridDetail final : public PhotoDetail {
    std::vector<std::uint8_t> bytes;
    HeifTyped typed;
    HeifGridPlan plan;
    HeifWindow window;
    unsigned tw{},th{};
public:
    explicit HeifGridDetail(std::vector<std::uint8_t>& input,unsigned expectedWidth,unsigned expectedHeight):typed(parse_heif_for_display(input)){
        const auto id=typed.graph.items.primary_id;
        if(select_heif_prediction_poster(typed,input)||select_heif_alpha(typed,id,input))
            throw HeifUnsupported("HEIF grid detail dependencies");
        project_heif_sdr(typed,id,input);
        plan=select_heif_grid(input,typed,id,true);
        const auto tile=select_heif_image_properties(typed,plan.tiles.front(),false);
        tw=tile.spatial->width;th=tile.spatial->height;
        window=take_heif_window(plan.grid.width,plan.grid.height,plan.properties);
        width=window.width;height=window.height;
        for(auto* t:plan.properties.transforms){
            if(auto* r=std::get_if<HeifRotation>(t);r&&(r->quarter_turns_ccw&1))
                std::swap(width,height);
        }
        if(width!=expectedWidth||height!=expectedHeight)
            throw HeifUnsupported("HEIF grid detail dimensions");
        bytes=std::move(input);
    }
    HeifGridDetail(const HeifGridDetail&)=delete;
    HeifGridDetail& operator=(const HeifGridDetail&)=delete;
    Image region(unsigned x,unsigned y,unsigned w,unsigned h,std::stop_token stop={})const override{
        if(stop.stop_requested()||!w||!h||w>width||h>height||x>width-w||y>height-h)
            throw std::runtime_error("HEIF detail bounds");
        // Invert orientation within the clean aperture before adding its origin.
        unsigned W=width,H=height;
        for(auto it=plan.properties.transforms.rbegin();it!=plan.properties.transforms.rend();++it){
            if(auto* r=std::get_if<HeifRotation>(*it)){
                for(unsigned i=0;i<r->quarter_turns_ccw;++i){
                    const auto left=H-y-h;
                    y=x;x=left;
                    std::swap(w,h);std::swap(W,H);
                }
            }else if(auto* m=std::get_if<HeifMirror>(*it)){
                if(m->axis)x=W-x-w;else y=H-y-h;
            }
        }
        x+=window.x;y+=window.y;
        W=plan.grid.width;H=plan.grid.height;
        // Two extra samples retain the global chroma interpolation footprint.
        // Tile origins are multiples of four, preserving the original phase.
        const unsigned col=(x>2?x-2:0)/tw,row=(y>2?y-2:0)/th;
        const unsigned right=std::min(W,x+w+2),bottom=std::min(H,y+h+2);
        const unsigned cols=(right+tw-1)/tw-col,rows=(bottom+th-1)/th-row;
        const unsigned cw=std::min(W,(col+cols)*tw)-col*tw,ch=std::min(H,(row+rows)*th)-row*th;
        if(std::uint64_t(cw)*ch>16u*1024*1024||col+cols>plan.grid.columns||row+rows>plan.grid.rows)
            throw std::runtime_error("HEIF detail work limit");
        HeifGridPlan sub{{rows,cols,cw,ch},plan.properties,{},false};
        for(unsigned j=row;j<row+rows;++j){
            auto begin=plan.tiles.begin()+std::size_t(j)*plan.grid.columns+col;
            sub.tiles.insert(sub.tiles.end(),begin,begin+cols);
        }
        auto samples=decode_heif_grid_samples(bytes,typed,sub,false,4);
        if(stop.stop_requested())throw std::runtime_error("HEIF detail cancelled");
        auto rgb=render_heif_srgb(samples.picture,samples.color,bytes,sub.properties.icc,4);
        x-=col*tw;y-=row*th;
        if(x+w>rgb.width||y+h>rgb.height)throw std::runtime_error("HEIF detail size");
        Image out{w,h,std::vector<std::uint8_t>(4ull*w*h)};
        for(unsigned j=0;j<h;++j)
            std::copy_n(rgb.pixels.data()+4ull*((y+j)*rgb.width+x),4ull*w,out.pixels.data()+4ull*j*w);
        return apply_heif_transforms(std::move(out),sub.properties);
    }
};
inline std::shared_ptr<const PhotoDetail> heif_overview_detail(std::vector<std::uint8_t>& input,const Image& preview){
    if(std::uint64_t(preview.width)*preview.height<=16ull*1024*1024)return {};
    try{
        return std::make_shared<HeifGridDetail>(input,2*preview.width,2*preview.height);
    }catch(const std::runtime_error&){ /* Keep the decoded base when refinement is unavailable. */ }
    return {};
}
}
