#include "heif_playback.hpp"
#include "heif_direct.hpp"
#include "bmff_track.hpp"
#include "hevc_cabac.hpp"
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
// An all-skip P slice with a single previous picture and no temporal
// candidate predicts the same samples. At the top left every candidate
// has zero motion. By induction the same is true across the coding tree.
// Verify ALL CUs, reference linkage and termination before reusing pixels.
void check_repeat(const HevcPicture& pic){
    const auto& p=pic.pps;
    const auto& s=pic.sps.core.prefix;
    const auto& sl=pic.slices.front();
    const auto& h=sl.header;
    if(pic.slices.size()!=1||!h.first||h.type!=1||!h.output||h.sao_luma||h.sao_chroma||
       p.transquant_bypass||p.tiles||p.wpp||p.extension_present||s.separate_plane||
       !h.merge_candidates||s.min_cb_log2<3||s.ctb_log2>6||s.min_cb_log2>s.ctb_log2)
        throw HeifUnsupported("HEIF predictive tools");
    HevcCabac entropy(B(sl.nal.rbsp).subspan(h.data_rbsp_offset));
    auto init=[&](unsigned v){return init_hevc_cabac(v,h.qp);};
    HevcCabacContext split[]={init(107),init(139),init(126)};
    HevcCabacContext skip[]={init(197),init(185),init(201)};
    auto merge=init(122);
    const unsigned minimum=1u<<s.min_cb_log2,ctb=1u<<s.ctb_log2;
    if(s.width%minimum||s.height%minimum)throw HeifUnsupported("HEIF partial coding unit");
    std::vector<unsigned char> above(s.width/minimum),left(s.height/minimum);
    auto unit=[&](auto&& self,unsigned x,unsigned y,unsigned side,unsigned depth)->void{
        if(x>=s.width||y>=s.height)return;
        unsigned index=unsigned(x&&left[y/minimum]>depth)+unsigned(y&&above[x/minimum]>depth);
        if(side>minimum&&(x+side>s.width||y+side>s.height||entropy.regular(split[index]))){
            for(unsigned k=0;k<4;k++)self(self,x+(k%2)*(side/2),y+(k/2)*(side/2),side/2,depth+1);
            return;
        }
        if(!entropy.regular(skip[unsigned(x!=0)+unsigned(y!=0)]))throw HeifUnsupported("HEIF moving or residual CU");
        if(h.merge_candidates>1&&entropy.regular(merge)){
            for(unsigned k=2;k<h.merge_candidates&&entropy.bypass();++k){}
        }
        std::fill_n(above.begin()+x/minimum,side/minimum,static_cast<unsigned char>(depth));
        std::fill_n(left.begin()+y/minimum,side/minimum,static_cast<unsigned char>(depth));
    };
    for(unsigned y=0;y<s.height;y+=ctb)for(unsigned x=0;x<s.width;x+=ctb){
        unit(unit,x,y,ctb,0);
        if(entropy.terminate()!=(y+ctb>=s.height&&x+ctb>=s.width))
            throw HeifUnsupported("HEIF prediction termination");
    }
}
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
    HevcPicture picture(B b,unsigned i,std::uint64_t limit)const{
        const auto sample=track.samples.at(i);
        HeifItem item{};item.id=1;item.located=true;item.type=fourcc('h','v','c','1');
        item.total_size=sample.size();item.extents.push_back({std::size_t(sample.data()-b.data()),sample.size()});
        auto pic=parse_hevc_picture(b,item,config,true);
        const auto& s=pic.sps.core.prefix;
        if(std::uint64_t(s.width)*s.height>limit||s.display_width!=width||s.display_height!=height||
           s.luma_depth!=config.luma_depth||s.chroma!=config.chroma_format)
            throw HeifUnsupported("HEIF sample geometry or format");
        return pic;
    }
    std::vector<unsigned> sources;
    void index_sources(B b){
        if(track.reordered)throw HeifUnsupported("HEIF composition order");
        unsigned poc=0,pps=0;
        bool previous=false;
        for(unsigned i=0;i<track.samples.size();++i){
            auto pic=picture(b,i,64u*1024*1024);
            const auto& sl=pic.slices.front();
            if(!sl.header.output)throw HeifUnsupported("HEIF hidden picture");
            if(sl.header.type==1){
                if(!previous||pic.pps.id!=pps||
                   sl.header.poc!=((poc+1)&((1u<<pic.sps.core.prefix.poc_bits)-1)))
                    throw HeifUnsupported("HEIF prediction source");
                check_repeat(pic);
                sources.push_back(sources.back());
            }else sources.push_back(i);
            previous=sl.nal.type>=16||(sl.nal.type&1);
            pps=pic.pps.id;poc=sl.header.poc;
        }
    }
    Image frame(B b,unsigned i,std::uint64_t limit,unsigned workers)const{
        auto pic=picture(b,sources.empty()?i:sources.at(i),limit);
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
    if(t.order.size()<2)throw HeifUnsupported("HEIF poster only");
    if(t.predictive)stream_->timeline.index_sources(b);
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
    const auto& sources=stream_->timeline.sources;
    // Repeated independent samples can share a byte range. Keep each
    // presentation and delay without reconstructing the same picture.
    const auto a=t.samples[t.order[index_]],b=t.samples[t.order[next]];
    const bool same=sources.empty()?(!t.predictive&&a.data()==b.data()&&a.size()==b.size()):
        sources[t.order[next]]==sources[t.order[index_]];
    if(!same)current_=stream_->decode(next);
    index_=next;
    return true;
}
}
