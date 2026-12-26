#include "bmff_track.hpp"
#include "decode_policy.hpp"
#include "avif_playback.hpp"
#include "av1_color.hpp"
#include "av1_inter.hpp"
#include "avif_raster.hpp"
#include "avif_transform.hpp"
#include "heif_icc.hpp"
#include <algorithm>
#include <future>
#include <numeric>
#include <string_view>
namespace cpv {
namespace {
using namespace bmff_track;
Av1NativeRaster key(B sample, const AvifImageInfo &info) {
    bool seq = false, frame = false;
    auto units=parse_av1_obus(sample);
    if(std::ranges::any_of(units,[](auto o){return o.spatial_id||o.temporal_id;})){
        Av1Video video;
        auto picture=video.decode(sample,true);
        const auto& r=picture->raster;
        require(r.planes[0].width==info.width&&r.planes[0].height==info.height);
        return present_av1_picture(*picture);
    }
    for (auto o : units) {
        require(o.type == 1 || o.type == 2 || o.type == 3 || o.type == 4 || o.type == 5 || o.type == 6 || o.type == 15);
        if (o.type == 1) {
            require(!seq);
            seq = true;
            auto s = parse_av1_sequence(sample.subspan(o.payload_offset, o.payload_size));
            require(s.max_width == info.width && s.max_height == info.height);
        }
        if (o.type == 3 || o.type == 6) {
            require(seq && !frame);
            frame = true;
        }
    }
    require(frame);
    auto r = decode_av1_native_raster(sample);
    require(r.planes[0].width == info.width && r.planes[0].height == info.height);
    return r;
}
} // namespace
AvifKind avif_kind(B b) {
    if (b.size() < 12 || get(b, 4) != fourcc('f', 't', 'y', 'p'))
        return AvifKind::none;
    try{
        auto f=parse_bmff(b);
        if(f.av1_brand)return f.sequence_brand?AvifKind::sequence:AvifKind::still;
    }catch(const std::runtime_error&){ /* let the normal signature dispatcher decide */ }
    return AvifKind::none;
}
// Keep sample spans and ICC offsets backed by one immutable allocation.
// Large timelines reuse the AV1 reference slots instead of retaining BGRA
// for the whole animation. Only one worker touches the decoder at a time.
struct AvifPlayback::Stream {
    std::vector<std::uint8_t> storage;
    AvifImageInfo info;
    std::vector<HeifColor> profiles;
    Track color, alpha;
    Av1Video colors, masks;
    std::vector<std::uint16_t> fixedAlpha;
    unsigned alphaDepth{};
    bool constantMask{};
    std::future<Image> pending; // destroyed first, joins before storage goes away

    size_t decoded{};
    Image frame(B b, size_t position) {
        auto i = color.order[position];
        if (!position || decoded > i)
            decoded = 0;
        if (!decoded) {
            colors = Av1Video{};
            masks = Av1Video{};
        }
        // Decode skipped dependency pictures without compositing them.
        while (decoded < i) {
            if (color.predictive)
                colors.decode(color.samples[decoded],true);
            if (info.alpha && !constantMask && alpha.predictive)
                masks.decode(alpha.samples[decoded],true);
            ++decoded;
        }
        ++decoded;
        // Hold the reference slot alive during conversion. Only film grain
        // or limited-range alpha needs a mutable copy of the samples.
        auto decode = [&](Av1Video &video,const Track &track,auto&& consume) {
            if(!track.predictive)return consume(key(track.samples[i],info));
            auto picture=video.decode(track.samples[i],true);
            const auto& r=picture->raster;
            require(r.planes[0].width==info.width&&r.planes[0].height==info.height);
            if(picture->grain.apply)return consume(present_av1_picture(*picture));
            return consume(r);
        };
        auto out=decode(colors,color,[&](const Av1NativeRaster& r){
            const auto& s=r.sequence;
            require(s.depth==info.depth&&s.mono==info.mono&&s.sx==info.sx&&s.sy==info.sy);
            const Av1DisplayColor metadata{info.color.primaries,info.color.transfer,info.color.matrix,
                                           unsigned(info.color.full_range)};
            return av1_to_bgra(r,true,0,3,&metadata);
        });
        for (auto &c : profiles)
            if (c.type == fourcc('p', 'r', 'o', 'f') || c.type == fourcc('r', 'I', 'C', 'C')) {
                heif_icc_to_srgb(out, b, &c, 2, true);
                break;
            }
        if(!fixedAlpha.empty()){
            apply_avif_alpha(out,fixedAlpha,info.width,info.height,alphaDepth);
        }else if (info.alpha) {
            decode(masks,alpha,[&](const Av1NativeRaster& mask){
                require(mask.sequence.mono);
                alphaDepth=mask.sequence.depth;
                std::span<const std::uint16_t> samples=mask.planes[0].samples;
                std::vector<std::uint16_t> expanded;
                if(!mask.sequence.full_range){
                    const int step=1<<(alphaDepth-8),range=219*step,maximum=256*step-1;
                    expanded.reserve(samples.size());
                    for(auto v:samples)
                        expanded.push_back(std::uint16_t((std::clamp(int(v)-16*step,0,range)*maximum+range/2)/range));
                    samples=expanded;
                }
                apply_avif_alpha(out,samples,info.width,info.height,alphaDepth);
                if(constantMask)fixedAlpha.assign(samples.begin(),samples.end());
            });
        }
        return apply_avif_transforms(std::move(out), info.transforms);
    }
};
AvifPlayback::AvifPlayback(AvifPlayback &&) noexcept = default;
AvifPlayback &AvifPlayback::operator=(AvifPlayback &&) noexcept = default;
AvifPlayback::~AvifPlayback() = default;

AvifPlayback::AvifPlayback(B b):AvifPlayback(b,nullptr){}
AvifPlayback::AvifPlayback(std::vector<std::uint8_t>&& b):AvifPlayback(B(b),&b){}
AvifPlayback::AvifPlayback(B b,std::vector<std::uint8_t>* owned) {
    auto reader=std::make_unique<Stream>();
    auto& info=reader->info;
    info=inspect_avif_for_display(b);
    const MediaData data(b);
    auto movie=data.movie;
    auto &color = reader->color;
    auto &alpha = reader->alpha;
    auto mvhd = child(movie, "mvhd");
    require(mvhd.empty() || mvhd[0] <= 1);
    auto movieScale = mvhd.empty() ? 0 : get(mvhd, mvhd[0] ? 20 : 12);
    require(mvhd.empty() || movieScale);
    unsigned boxes = 0;
    while (!movie.empty()) {
        auto size = get(movie, 0);
        require(++boxes <= 4096 && size >= 8 && size <= movie.size());
        if (get(movie, 4) == fourcc('t', 'r', 'a', 'k')) {
            auto trak = movie.subspan(8, size - 8), media = child(trak, "mdia");
            auto kind = get(child(media, "hdlr"), 8);
            // Legacy picture tracks can carry an auxiliary reference
            // despite sharing the primary track's handler type.
            if (kind == fourcc('p', 'i', 'c', 't') && child(child(trak, "tref"), "auxl").size() == 4)
                kind = fourcc('a', 'u', 'x', 'v');
            if (kind == fourcc('p', 'i', 'c', 't') || kind == fourcc('v', 'i', 'd', 'e')) {
                require(color.samples.empty());
                color = read_track(trak, media, data,movieScale);
            } else if (kind == fourcc('a', 'u', 'x', 'v') && info.alpha) {
                require(alpha.samples.empty());
                alpha = read_track(trak, media, data,movieScale,false,false,true);
            }
        }
        movie = movie.subspan(size);
    }
    auto n = color.samples.size();
    // A single auxiliary sample can cover the complete color timeline.
    // Compare the rounded track durations before reusing a static matte.
    reader->constantMask=info.alpha&&n>1&&alpha.samples.size()==1&&!alpha.predictive&&
        alpha.order.size()==1&&alpha.order.front()==0&&alpha.delays.size()==1&&
        alpha.delays.front()==std::accumulate(color.delays.begin(),color.delays.end(),std::uint64_t{});
    require(n && (!info.alpha ||reader->constantMask||
            (alpha.samples.size() == n && alpha.delays == color.delays && alpha.order == color.order)));
    std::uint64_t steps = 0, decoded = 0;
    for (auto index : color.order) {
        if (index < decoded)
            decoded = 0;
        steps += index + 1 - decoded;
        decoded = index + 1;
    }
    require(std::uint64_t(info.width) * info.height * steps <= 512 * 1024 * 1024 && steps <= 4096);
    delays_ = std::move(color.delays);
    plays_ = color.plays;
    auto graph = parse_heif_properties(b);
    auto item = parse_avif_item(b, graph, info.primary_id);
    reader->profiles=std::move(item.colors);
    std::uint64_t work = 0;
    for (size_t i = 0; i < n; ++i) {
        work += color.samples[i].size() + (i<alpha.samples.size() ? alpha.samples[i].size() : 0);
        require(work <= 256 * 1024 * 1024);
    }
    if (delays_.size()==1) {
        for (size_t i = 0; i < delays_.size(); ++i)
            frames_.push_back(reader->frame(b, i));
        return;
    }
    require(b.size() <= 256 * 1024 * 1024);
    // Validate frame zero before consuming the input. If it fails the
    // caller still owns the original bytes for the poster fallback.
    frames_.push_back(reader->frame(b,0));
    if(owned)reader->storage=std::move(*owned);
    else reader->storage.assign(b.begin(), b.end());
    for (auto track : {&color, &alpha})
        for (auto &sample : track->samples)
            sample = B(reader->storage).subspan(size_t(sample.data() - b.data()), sample.size());
    stream_ = std::move(reader);
    prefetch();
}
void AvifPlayback::prefetch() {
    // Do not occupy a worker for long holds, serial requests or large
    // decoded frames. The synchronous path uses the same reference state.
    if(decode_policy.serial||delays_[current_]>=1000||frames_[0].pixels.size()>(32u<<20))return;
    auto state = stream_.get();
    size_t next = current_ + 1;
    if (next == delays_.size()) {
        if (plays_ && loops_ + 1 >= plays_)
            return;
        next = 0;
    }
    try {
        state->pending = std::async(std::launch::async, [state, next, policy=decode_policy] {
            ScopedDecodePolicy scope(policy);
            return state->frame(state->storage, next);
        });
    } catch (const std::system_error &) { /* synchronous fallback in advance */
    }
}
bool AvifPlayback::advance() {
    if (done_)
        return false;
    if (current_ + 1 == delays_.size()) {
        ++loops_;
        if (plays_ && loops_ >= plays_) {
            done_ = true;
            return false;
        }
        current_ = 0;
    } else
        ++current_;
    if (stream_) {
        try {
            frames_[0] = stream_->pending.valid() ? stream_->pending.get() : stream_->frame(stream_->storage, current_);
            prefetch();
        } catch (...) {
            done_ = true;
            throw;
        }
    }
    return true;
}
} // namespace cpv
