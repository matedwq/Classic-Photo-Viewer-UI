#pragma once
#include "avif_container.hpp"
#include <algorithm>
#include <string_view>
namespace cpv::bmff_track {
using B = std::span<const std::uint8_t>;
inline void require(bool ok) {
    if (!ok)
        throw AvifUnsupported("AVIF invalid or unsupported sample track");
}
inline unsigned get(B b, size_t p) {
    require(p <= b.size() && b.size() - p >= 4);
    return fourcc(char(b[p]), char(b[p + 1]), char(b[p + 2]), char(b[p + 3]));
}
inline std::uint64_t wide(B b, size_t p) {
    return (std::uint64_t(get(b, p)) << 32) | get(b, p + 4);
}
inline B child(B b, std::string_view type) {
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
// Nonfragmented AVIS and HEVC image tracks in presentation order. Sync indices are one-based.
inline Track read_track(B bytes, B trak, B media, B mdat,unsigned movieScale,bool hevc=false,bool poster=false) {
    Track track;
    auto mdhd = child(media, "mdhd");
    require(!mdhd.empty() && mdhd[0] <= 1);
    auto scale = get(mdhd, mdhd[0] ? 20 : 12);
    require(scale != 0);
    auto elst = child(child(trak, "edts"), "elst");
    struct Edit {std::uint64_t start,length;unsigned rate=65536;};
    std::vector<Edit> edits;
    if (!elst.empty()&&!poster) {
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
    if(child(table, "ctts").data()){
        require(hevc);
        track.predictive=true; // Only expose the initial IDR as a poster.
    }
    auto desc = child(table, "stsd");
    require(get(desc, 4) == 1 && get(desc, 12) == (hevc?fourcc('h','v','c','1'):fourcc('a', 'v', '0', '1')));
    auto sizes = child(table, "stsz"), times = child(table, "stts"), sync = child(table, "stss");
    auto n = get(sizes, 8), fixed = get(sizes, 4);
    require(n >= (hevc?1u:2u) && n <= 1024);
    if (sync.data()) {
        const auto count = get(sync, 4);
        require(count && count <= n && get(sync, 8) == 1);
        unsigned last = 0;
        for (unsigned i = 0; i < count; ++i) {
            const auto index = get(sync, 8 + 4 * i);
            require(index > last && index <= n);
            last = index;
        }
        track.predictive |= count < n;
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
}
