#include "av1_prefilter_frame.hpp"
#include "av1_grain_header.hpp"
#include <algorithm>
#include <utility>
namespace cpv {
namespace {
void validate_axis(const std::vector<unsigned>& starts,unsigned end,unsigned sb){
    if(starts.size()<2||starts.size()>65||starts.front()!=0||starts.back()!=end)
        throw std::runtime_error("AV1 prefilter tile axis");
    for(std::size_t i=1;i<starts.size();++i)
        if(starts[i]<=starts[i-1]||(i+1<starts.size()&&starts[i]%sb))
            throw std::runtime_error("AV1 prefilter tile boundary");
}
}
Av1PrefilterAssembler::Av1PrefilterAssembler(const Av1Sequence& s,const Av1FramePrefix& f,
    const Av1TileLayout& layout):layout_(layout){
    if((s.depth!=8&&s.depth!=10&&s.depth!=12)||s.mono>1||s.sx>1||s.sy>s.sx||s.sb128>1||
       !f.width||!f.height||f.width>65536||f.height>65536||
       f.mi_cols!=2*((f.width+7)/8)||f.mi_rows!=2*((f.height+7)/8))
        throw std::runtime_error("AV1 prefilter frame geometry");
    const unsigned sb=s.sb128?32:16;
    validate_axis(layout.col_starts,f.mi_cols,sb);
    validate_axis(layout.row_starts,f.mi_rows,sb);
    count_=static_cast<unsigned>((layout.col_starts.size()-1)*(layout.row_starts.size()-1));
    result_.sequence=s;result_.frame=f;result_.plane_count=s.mono?1u:3u;
    std::uint64_t total=0;
    for(unsigned p=0;p<result_.plane_count;++p){
        auto& a=result_.planes[p];const unsigned sx=p?s.sx:0,sy=p?s.sy:0;
        a.width=(f.width+((1u<<sx)-1))>>sx;a.height=(f.height+((1u<<sy)-1))>>sy;
        a.stride=(4*f.mi_cols)>>sx;a.padded_height=(4*f.mi_rows)>>sy;
        total+=std::uint64_t(a.stride)*a.padded_height;
    }
    if(total>128ull*1024*1024)throw std::runtime_error("AV1 prefilter frame budget");
    for(unsigned p=0;p<result_.plane_count;++p){
        auto& a=result_.planes[p];a.pixels.resize(std::size_t(a.stride)*a.padded_height,65535);
    }
}
void Av1PrefilterAssembler::add(const Av1TileExtent& t,const Av1TileReconstruction& tile){
    const unsigned cols=static_cast<unsigned>(layout_.col_starts.size()-1);
    if(finished_||!tile.finished()||next_>=count_||t.id!=next_||t.row!=next_/cols||t.col!=next_%cols||
       t.mi_x0!=layout_.col_starts[t.col]||t.mi_x1!=layout_.col_starts[t.col+1]||
       t.mi_y0!=layout_.row_starts[t.row]||t.mi_y1!=layout_.row_starts[t.row+1])
        throw std::runtime_error("AV1 prefilter tile sequence");
    // Preflight all planes before committing any tile pixels.
    std::array<Av1PredictionPlane,3> views{};
    for(unsigned p=0;p<result_.plane_count;++p){
        const unsigned sx=p?result_.sequence.sx:0,sy=p?result_.sequence.sy:0;
        const auto v=tile.plane(p);const auto& dst=result_.planes[p];
        if(v.tile_x0!=(4*t.mi_x0>>sx)||v.tile_x1!=(4*t.mi_x1>>sx)||
           v.tile_y0!=(4*t.mi_y0>>sy)||v.tile_y1!=(4*t.mi_y1>>sy)||
           v.tile_x1>dst.stride||v.tile_y1>dst.padded_height||
           v.tile_x1>v.width||v.tile_y1>v.height||v.stride<v.width||
           v.height>v.pixels.size()/v.stride)
            throw std::runtime_error("AV1 prefilter tile plane geometry");
        views[p]=v;
    }
    for(unsigned p=0;p<result_.plane_count;++p){
        const auto& v=views[p];auto& dst=result_.planes[p];
        for(unsigned y=v.tile_y0;y<v.tile_y1;++y)
            std::copy_n(v.pixels.begin()+std::size_t(y)*v.stride+v.tile_x0,v.tile_x1-v.tile_x0,
                        dst.pixels.begin()+std::size_t(y)*dst.stride+v.tile_x0);
    }
    ++next_;
}
Av1PrefilterFrame Av1PrefilterAssembler::finish(){
    if(finished_||next_!=count_)throw std::runtime_error("AV1 prefilter incomplete frame");
    finished_=true;return std::move(result_);
}
Av1PrefilterFrame decode_av1_prefilter_frame(std::span<const std::uint8_t> data){
    const auto obus=parse_av1_obus(data);
    const Av1Obu* seq=nullptr;const Av1Obu* frame=nullptr;
    for(const auto& o:obus){
        if(o.type==1){if(seq||frame)throw std::runtime_error("AV1 prefilter sequence ordering");seq=&o;}
        if(o.type==3||o.type==6){if(!seq||frame)throw std::runtime_error("AV1 prefilter frame ordering");frame=&o;}
    }
    if(!seq||!frame)throw std::runtime_error("AV1 prefilter missing sequence/frame");
    if(frame->temporal_id||frame->spatial_id)throw Av1FrameUnsupported("AV1 prefilter layer selection deferred");
    const auto s=parse_av1_sequence(data.subspan(seq->payload_offset,seq->payload_size));
    const auto payload=data.subspan(frame->payload_offset,frame->payload_size);
    const auto f=parse_av1_frame_prefix(payload,s);
    const auto t=parse_av1_tile_layout(payload,s,f);
    const auto q=parse_av1_quantization(payload,s,f,t);
    const auto fh=parse_av1_filter_header(payload,s,f,q);
    const auto g=parse_av1_grain_header(payload,s,f,fh,frame->type);
    const auto groups=collect_av1_tile_groups(data,t,g.header_bytes);
    Av1PrefilterAssembler result(s,f,t);
    for(const auto& group:groups)for(const auto& v:group.tiles){
        Av1RangeDecoder decoder(data.subspan(v.offset,v.size),!f.disable_cdf);
        Av1TileResidualReader reader(decoder,s,f,q,fh,v.mi_y0,v.mi_y1,v.mi_x0,v.mi_x1);
        Av1TileReconstruction tile(s,f,q,v.mi_y0,v.mi_y1,v.mi_x0,v.mi_x1);
        while(reader.next([&](const Av1LeafPrefix& l,const Av1ResidualUnit& u){tile.write(l,u);})){}
        tile.finish();decoder.finish();
        result.add(v,tile);
    }
    return result.finish();
}
}
