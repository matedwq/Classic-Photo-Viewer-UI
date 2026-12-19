#include "avif_playback.hpp"
#include "av1_color.hpp"
#include "av1_inter.hpp"
#include "avif_raster.hpp"
#include "avif_transform.hpp"
#include "heif_icc.hpp"
#include <algorithm>
#include <future>
#include <string_view>
namespace cpv {
namespace {
using B = std::span<const std::uint8_t>;
void require(bool ok) {
    if (!ok)
        throw AvifUnsupported("AVIF invalid or unsupported sample track");
}
unsigned get(B b, size_t p) {
    require(p <= b.size() && b.size() - p >= 4);
    return fourcc(char(b[p]), char(b[p + 1]), char(b[p + 2]), char(b[p + 3]));
}
std::uint64_t wide(B b, size_t p) {
    return (std::uint64_t(get(b, p)) << 32) | get(b, p + 4);
}
B child(B b, std::string_view type) {
    unsigned count = 0;
    B found;
    while (!b.empty()) {
        auto n = get(b, 0);
        require(n >= 8 && n <= b.size() && ++count <= 4096);
        if (get(b, 4) == fourcc(type[0], type[1], type[2], type[3])) {
            require(!found.data());
            found = b.subspan(8, n - 8);
        }
        b = b.subspan(n);
    }
    return found;
}
struct Track {
    bool predictive{};
    std::vector<B> samples;
    std::vector<unsigned> delays,order;
    std::uint64_t plays{1}; // zero means indefinite
};
// Nonfragmented AVIS in presentation order. Sync indices are one-based.
Track read_track(B bytes, B trak, B media, B mdat,unsigned movieScale) {
    Track track;
    auto mdhd = child(media, "mdhd");
    require(!mdhd.empty() && mdhd[0] <= 1);
    auto scale = get(mdhd, mdhd[0] ? 20 : 12);
    require(scale != 0);
    auto elst = child(child(trak, "edts"), "elst");
    struct Edit {std::uint64_t start,length;unsigned rate=65536;};
    std::vector<Edit> edits;
    if (!elst.empty()) {
        unsigned count = get(elst, 4);
        require(elst[0] <= 1 && count && count <= 256);
        bool wideFields = elst[0] != 0;
        unsigned field = wideFields ? 8 : 4;
        std::uint64_t segment = 0;
        for (unsigned i = 0; i < count; ++i) {
            unsigned offset = 8 + i * (field * 2 + 4);
            auto length = wideFields ? wide(elst, offset) : get(elst, offset);
            auto start = wideFields ? wide(elst, offset + field) : get(elst, offset + field);
            const unsigned rate=get(elst,offset+2*field);
            require(length && length <= UINT64_MAX - segment && rate>=4096 && rate<=16*65536);
            segment += length;
            require(start <= (wideFields ? std::uint64_t(INT64_MAX) : INT32_MAX));
            // Media timestamps and movie durations have different scales.
            // Keep the usual complete, zero-origin track when mvhd is absent.
            if (!movieScale) {
                require(!start && count == 1 && rate==65536);
                continue;
            }
            require(length <= (UINT64_MAX - movieScale / 2) / scale);
            auto ticks = (length * scale + movieScale / 2) / movieScale;
            if(rate!=65536){
                require(ticks <= (UINT64_MAX-32768)/rate);
                ticks=(ticks*rate+32768)/65536;
            }
            require(ticks && ticks <= UINT64_MAX - start);
            edits.push_back({start, ticks,rate});
        }
        if (elst[3] & 1) {
            auto tkhd = child(trak, "tkhd");
            require(!tkhd.empty() && tkhd[0] <= 1);
            const auto duration = tkhd[0] ? wide(tkhd, 28) : get(tkhd, 20);
            if (duration == (tkhd[0] ? UINT64_MAX : UINT32_MAX) || duration == INT64_MAX)
                track.plays = 0;
            else {
                require(duration && duration % segment == 0);
                track.plays = duration / segment;
            }
        }
    }
    auto table = child(child(media, "minf"), "stbl");
    require(!child(table, "ctts").data());
    auto desc = child(table, "stsd");
    require(get(desc, 4) == 1 && get(desc, 12) == fourcc('a', 'v', '0', '1'));
    auto sizes = child(table, "stsz"), times = child(table, "stts"), sync = child(table, "stss");
    auto n = get(sizes, 8), fixed = get(sizes, 4);
    require(n >= 2 && n <= 1024);
    if (sync.data()) {
        const auto count = get(sync, 4);
        require(count && count <= n && get(sync, 8) == 1);
        unsigned last = 0;
        for (unsigned i = 0; i < count; ++i) {
            const auto index = get(sync, 8 + 4 * i);
            require(index > last && index <= n);
            last = index;
        }
        track.predictive = count < n;
    }
    auto entries = get(times, 4);
    require(entries <= n);
    std::vector<std::uint64_t> starts{0};
    for (unsigned i = 0; i < entries; ++i) {
        unsigned count = get(times, 8 + i * 8), delta = get(times, 12 + i * 8);
        require(count && delta && count <= n + 1 - starts.size());
        for (unsigned j = 0; j < count; ++j)
            starts.push_back(starts.back() + delta);
    }
    require(starts.size() == n + 1);
    if (edits.empty())
        edits.push_back({0, starts.back()});
    std::uint64_t previous = 0;
    for (auto edit : edits) {
        require(edit.start < starts.back());
        std::uint64_t time=0;
        const auto origin=previous;
        for (unsigned j = 0; j < n; ++j) {
            auto begin = std::max(edit.start, starts[j]);
            auto end = std::min(edit.start + edit.length, starts[j + 1]);
            if (begin >= end)
                continue;
            require(track.order.size() < 1024);
            time += end - begin;
            auto ms = origin + std::uint64_t(double(time)*65536000.0/(double(scale)*edit.rate)+.5);
            require(ms - previous <= 3600000);
            track.order.push_back(j);
            track.delays.push_back(std::max(1u, unsigned(ms - previous)));
            previous = ms;
        }
    }
    require(!track.order.empty());
    auto map = child(table, "stsc"), offsets = child(table, "stco");
    auto co64 = child(table, "co64");
    require(bool(co64.data()) != bool(offsets.data()));
    if (co64.data())
        offsets = co64;
    unsigned chunks = get(offsets, 4), runs = get(map, 4);
    require(chunks && chunks <= n && runs && runs <= chunks && get(map, 8) == 1);
    unsigned run = 0;
    auto start = size_t(mdat.data() - bytes.data());
    for (unsigned j = 1; j <= chunks; ++j) {
        if (run + 1 < runs && get(map, 20 + run * 12) == j)
            ++run;
        unsigned count = get(map, 12 + run * 12);
        require(get(map, 16 + run * 12) == 1 && count && count <= n - track.samples.size());
        size_t off = co64.data() ? wide(offsets, j * 8) : get(offsets, 4 + j * 4);
        require(off >= start);
        for (unsigned k = 0; k < count; ++k) {
            auto len = fixed ? fixed : get(sizes, 12 + 4 * track.samples.size());
            require(len && off <= start + mdat.size() && len <= start + mdat.size() - off);
            track.samples.push_back(bytes.subspan(off, len));
            off += len;
        }
    }
    require(run + 1 == runs && track.samples.size() == n);
    return track;
}
Av1NativeRaster key(B sample, const AvifImageInfo &info) {
    bool seq = false, frame = false;
    for (auto o : parse_av1_obus(sample)) {
        require(o.type == 1 || o.type == 2 || o.type == 3 || o.type == 4 || o.type == 5 || o.type == 6 || o.type == 15);
        if (o.type == 1) {
            require(!seq);
            seq = true;
            auto s = parse_av1_sequence(sample.subspan(o.payload_offset, o.payload_size));
            require(s.max_width == info.width && s.max_height == info.height && s.depth == info.depth);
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
                colors.decode(color.samples[decoded]);
            if (info.alpha && alpha.predictive)
                masks.decode(alpha.samples[decoded]);
            ++decoded;
        }
        ++decoded;
        auto decode = [&](Av1Video &video, const Track &track, size_t index) -> Av1NativeRaster {
            if (!track.predictive)
                return key(track.samples[index], info);
            auto picture = video.decode(track.samples[index]);
            const auto &r = picture->raster;
            require(r.sequence.depth == info.depth && r.planes[0].width == info.width &&
                    r.planes[0].height == info.height);
            return present_av1_picture(*picture);
        };
        auto raster = decode(colors, color, i);
        auto &s = raster.sequence;
        require(s.mono == info.mono && s.sx == info.sx && s.sy == info.sy);
        s.primaries = info.color.primaries;
        s.transfer = info.color.transfer;
        s.matrix = info.color.matrix;
        s.full_range = info.color.full_range;
        auto out = av1_to_bgra(raster, true);
        for (auto &c : profiles)
            if (c.type == fourcc('p', 'r', 'o', 'f') || c.type == fourcc('r', 'I', 'C', 'C')) {
                heif_icc_to_srgb(out, b, &c, 2, true);
                break;
            }
        if (info.alpha) {
            auto mask = decode(masks, alpha, i);
            require(mask.sequence.mono);
            if (!mask.sequence.full_range) {
                const int step = 1 << (info.depth - 8), range = 219 * step, maximum = 256 * step - 1;
                for (auto &v : mask.planes[0].samples)
                    v = std::uint16_t((std::clamp(int(v) - 16 * step, 0, range) * maximum + range / 2) / range);
            }
            apply_avif_alpha(out, mask.planes[0].samples, info.width, info.height, info.depth);
        }
        return apply_avif_transforms(std::move(out), info.transforms);
    }
};
AvifPlayback::AvifPlayback(AvifPlayback &&) noexcept = default;
AvifPlayback &AvifPlayback::operator=(AvifPlayback &&) noexcept = default;
AvifPlayback::~AvifPlayback() = default;

AvifPlayback::AvifPlayback(B b) {
    auto reader=std::make_unique<Stream>();
    auto& info=reader->info;
    info=inspect_avif_for_display(b);
    auto movie = child(b, "moov"), data = child(b, "mdat");
    require(!data.empty());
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
                color = read_track(b, trak, media, data,movieScale);
            } else if (kind == fourcc('a', 'u', 'x', 'v') && info.alpha) {
                require(alpha.samples.empty());
                alpha = read_track(b, trak, media, data,movieScale);
            }
        }
        movie = movie.subspan(size);
    }
    auto n = color.samples.size();
    require(n &&
            (!info.alpha || (alpha.samples.size() == n && alpha.delays == color.delays && alpha.order == color.order)));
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
        work += color.samples[i].size() + (info.alpha ? alpha.samples[i].size() : 0);
        require(work <= 256 * 1024 * 1024);
    }
    if (std::uint64_t(info.width) * info.height * steps <= 4 * 1024 * 1024) {
        for (size_t i = 0; i < delays_.size(); ++i)
            frames_.push_back(reader->frame(b, i));
        return;
    }
    require(b.size() <= 256 * 1024 * 1024);
    reader->storage.assign(b.begin(), b.end());
    for (auto track : {&color, &alpha})
        for (auto &sample : track->samples)
            sample = B(reader->storage).subspan(size_t(sample.data() - b.data()), sample.size());
    stream_ = std::move(reader);
    frames_.push_back(stream_->frame(stream_->storage, 0));
    prefetch();
}
void AvifPlayback::prefetch() {
    auto state = stream_.get();
    size_t next = current_ + 1;
    if (next == delays_.size()) {
        if (plays_ && loops_ + 1 >= plays_)
            return;
        next = 0;
    }
    try {
        state->pending = std::async(std::launch::async, [state, next] { return state->frame(state->storage, next); });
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
