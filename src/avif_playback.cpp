#include "avif_playback.hpp"
#include "av1_color.hpp"
#include "av1_inter.hpp"
#include "avif_raster.hpp"
#include "avif_transform.hpp"
#include "heif_icc.hpp"
#include <algorithm>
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
    std::vector<unsigned> delays;
    std::uint64_t plays{1}; // zero means indefinite
};
// Nonfragmented AVIS in presentation order. Sync indices are one-based.
Track read_track(B bytes, B trak, B media, B mdat) {
    Track track;
    auto mdhd = child(media, "mdhd");
    require(!mdhd.empty() && mdhd[0] <= 1);
    auto scale = get(mdhd, mdhd[0] ? 20 : 12);
    require(scale != 0);
    auto elst = child(child(trak, "edts"), "elst");
    if (!elst.empty()) {
        require(elst[0] <= 1 && get(elst, 4) == 1);
        const auto offset = elst[0] ? 16u : 12u;
        require(!get(elst, offset) && (!elst[0] || !get(elst, offset + 4)));
        require(get(elst, offset + (elst[0] ? 8 : 4)) == 65536);
        if (elst[3] & 1) {
            // Edit duration and track duration are both in movie timescale units.
            const auto segment = elst[0] ? wide(elst, 8) : get(elst, 8);
            auto tkhd = child(trak, "tkhd");
            require(segment && !tkhd.empty() && tkhd[0] <= 1);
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
    std::uint64_t time = 0, previous = 0;
    for (unsigned i = 0; i < entries; ++i) {
        auto count = get(times, 8 + i * 8), delta = get(times, 12 + i * 8);
        require(count && delta && count <= n - track.delays.size());
        // Round absolute timestamps so 24/30/60 Hz samples do not accumulate drift.
        for (unsigned j = 0; j < count; ++j) {
            time += delta;
            const auto ms = (1000 * time + scale / 2) / scale;
            require(ms - previous <= 3600000);
            track.delays.push_back(std::max(1u, unsigned(ms - previous)));
            previous = ms;
        }
    }
    require(track.delays.size() == n);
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
        require(o.type == 1 || o.type == 2 || o.type == 3 || o.type == 4 || o.type == 6 || o.type == 15);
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
AvifPlayback::AvifPlayback(B b) {
    auto info = inspect_avif_for_display(b);
    auto movie = child(b, "moov"), data = child(b, "mdat");
    require(!data.empty());
    Track color, alpha;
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
                color = read_track(b, trak, media, data);
            } else if (kind == fourcc('a', 'u', 'x', 'v') && info.alpha) {
                require(alpha.samples.empty());
                alpha = read_track(b, trak, media, data);
            }
        }
        movie = movie.subspan(size);
    }
    auto n = color.samples.size();
    require(n && (!info.alpha || alpha.delays == color.delays) &&
            std::uint64_t(info.width) * info.height * n <= 24 * 1024 * 1024);
    delays_ = std::move(color.delays);
    plays_ = color.plays;
    auto graph = parse_heif_properties(b);
    auto item = parse_avif_item(b, graph, info.primary_id);
    Av1Video colors, masks;
    auto decode = [&](Av1Video &video, const Track &track, size_t index) -> Av1NativeRaster {
        if (!track.predictive)
            return key(track.samples[index], info);
        auto picture = video.decode(track.samples[index]);
        const auto &r = picture->raster;
        require(r.sequence.depth == info.depth && r.planes[0].width == info.width &&
                r.planes[0].height == info.height);
        return present_av1_picture(*picture);
    };
    std::uint64_t work = 0;
    for (size_t i = 0; i < n; ++i) {
        work += color.samples[i].size() + (info.alpha ? alpha.samples[i].size() : 0);
        require(work <= 256 * 1024 * 1024);
        auto raster = decode(colors, color, i);
        auto &s = raster.sequence;
        require(s.mono == info.mono && s.sx == info.sx && s.sy == info.sy);
        s.primaries = info.color.primaries;
        s.transfer = info.color.transfer;
        s.matrix = info.color.matrix;
        s.full_range = info.color.full_range;
        auto out = av1_to_bgra(raster, true);
        for (auto &c : item.colors)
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
        frames_.push_back(apply_avif_transforms(std::move(out), info.transforms));
    }
}
bool AvifPlayback::advance() noexcept {
    if (done_)
        return false;
    if (current_ + 1 == frames_.size()) {
        ++loops_;
        if (plays_ && loops_ >= plays_) {
            done_ = true;
            return false;
        }
        current_ = 0;
    } else
        ++current_;
    return true;
}
} // namespace cpv
