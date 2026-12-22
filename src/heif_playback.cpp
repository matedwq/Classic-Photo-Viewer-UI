#include "heif_playback.hpp"
#include "heif_direct.hpp"
#include "bmff_track.hpp"
namespace cpv {
bool heif_timed(const BmffFile& f){
    return f.heif_brand&&f.sequence_brand&&!f.av1_brand&&
        std::ranges::any_of(f.top,[](const auto& b){return b.type==fourcc('m','o','o','v');});
}
bool heif_timed(std::span<const std::uint8_t> b){
    if(b.size()<12||bmff_track::get(b,4)!=fourcc('f','t','y','p'))return false;
    return heif_timed(parse_bmff(b));
}
namespace {
using namespace bmff_track;
struct Timeline {
    Track track;
    HevcConfig config;
    std::optional<HeifColor> nclx,icc;
    unsigned width{},height{};
    explicit Timeline(B b,bool poster=false)try{
        const MediaData data(b);
        auto movie=data.movie;
        auto mvhd=child(movie,"mvhd");
        require(!mvhd.empty()&&mvhd[0]<=1);
        unsigned scale=get(mvhd,mvhd[0]?20:12);
        require(scale!=0);
        for(unsigned boxes=0;!movie.empty();){
            unsigned n=get(movie,0);
            require(++boxes<=4096&&n>=8&&n<=movie.size());
            auto box=movie.first(n);movie=movie.subspan(n);
            if(get(box,4)!=fourcc('t','r','a','k'))continue;
            auto trak=box.subspan(8),media=child(trak,"mdia"),ref=child(trak,"tref");
            auto kind=get(child(media,"hdlr"),8);
            if((kind!=fourcc('p','i','c','t')&&kind!=fourcc('v','i','d','e'))||
               child(ref,"auxl").data()||child(ref,"thmb").data())continue;
            if(poster&&!track.samples.empty())continue;
            require(track.samples.empty());
            track=read_track(trak,media,data,scale,true,poster);
            auto desc=child(child(child(media,"minf"),"stbl"),"stsd");
            require(desc.size()>=94&&get(desc,8)==desc.size()-8);
            const auto dims=get(desc,40);width=dims>>16;height=dims&65535;
            auto property=[&](B payload,FourCC type){
                BmffBox p{};p.type=type;p.payload_offset=std::size_t(payload.data()-b.data());
                p.payload_size=payload.size();
                return parse_heif_property(b,p);
            };
            const auto props=desc.subspan(94);
            auto hv=child(props,"hvcC");require(!hv.empty());
            config=std::get<HevcConfig>(property(hv,fourcc('h','v','c','C')));
            if(auto col=child(props,"colr");!col.empty()){
                auto c=std::get<HeifColor>(property(col,fourcc('c','o','l','r')));
                if(c.type==fourcc('n','c','l','x'))nclx=c;else icc=c;
            }
        }
        require(!track.samples.empty());
    }catch(const AvifUnsupported&){throw HeifUnsupported("HEIF unsupported sample track");}
    Image frame(B b,unsigned i,std::uint64_t limit,unsigned workers)const{
        const auto sample=track.samples.at(i);
        HeifItem item{};item.id=1;item.located=true;item.type=fourcc('h','v','c','1');
        item.total_size=sample.size();item.extents.push_back({std::size_t(sample.data()-b.data()),sample.size()});
        auto pic=parse_hevc_picture(b,item,config,true);
        const auto& s=pic.sps.core.prefix;
        if(std::uint64_t(s.width)*s.height>limit||s.display_width!=width||s.display_height!=height||
           s.luma_depth!=config.luma_depth||s.chroma!=config.chroma_format)
            throw HeifUnsupported("HEIF sample geometry or format");
        return render_heif_srgb(reconstruct_hevc_visible(pic),resolve_heif_color(pic.sps.vui,nclx?&*nclx:nullptr),
                                b,icc?&*icc:nullptr,workers);
    }
};
}
Image heif_poster(B b,std::uint64_t limit,unsigned workers){
    Timeline t(b,true);
    return t.frame(b,t.track.predictive?0:t.track.order.front(),limit,workers);
}
struct HeifPlayback::Stream {
    std::vector<std::uint8_t> storage;
    Timeline timeline;
    explicit Stream(B b):timeline(b){}
    Image decode(std::size_t i)const{
        return timeline.frame(storage,timeline.track.order.at(i),64u*1024*1024,4);
    }
};
HeifPlayback::HeifPlayback(B b):HeifPlayback(std::vector<std::uint8_t>(b.begin(),b.end())){}
HeifPlayback::HeifPlayback(std::vector<std::uint8_t>&& b):stream_(std::make_unique<Stream>(b)){
    const auto& t=stream_->timeline.track;
    if(t.predictive||t.order.size()<2)throw HeifUnsupported("HEIF poster only");
    // Keep the input available for the poster fallback until the first
    // frame succeeds. Swapping the vectors preserves the sample spans.
    current_=stream_->timeline.frame(b,t.order.front(),64u*1024*1024,4);
    stream_->storage.swap(b);
}
HeifPlayback::~HeifPlayback()=default;
HeifPlayback::HeifPlayback(HeifPlayback&&) noexcept=default;
std::uint32_t HeifPlayback::delay_ms()const noexcept{return stream_->timeline.track.delays[index_];}
bool HeifPlayback::advance(){
    if(ended_)return false;
    const auto& t=stream_->timeline.track;
    auto next=index_+1;
    if(next==t.order.size()){
        ++plays_;
        if(t.plays&&plays_>=t.plays){ended_=true;return false;}
        next=0;
    }
    current_=stream_->decode(next);index_=next;
    return true;
}
}
