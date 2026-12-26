// MJ2 uses independently coded JPEG 2000 samples. Keep the compressed
// movie alive in ScenePlayback and decode only the requested sample.
namespace cpv::scene {
static bool motion(B b) noexcept {
    return b.size() >= 24 && text(b.subspan(4, 8)) == "jP  \r\n\x87\n" && text(b.subspan(16, 8)) == "ftypmjp2";
}
static B child(B b, S kind) {
    for (unsigned i = 0; !b.empty(); ++i) {
        require(i < 4096);
        size_t n = be(b, 0), head = 8;
        if (n == 1) {
            require(!be(b, 8));
            n = be(b, 12);
            head = 16;
        } else if (!n)
            n = b.size();
        require(n >= head && n <= b.size());
        if (text(b.subspan(4, 4)) == kind)
            return b.subspan(head, n - head);
        b = b.subspan(n);
    }
    throw std::runtime_error("Missing MJ2 box");
}
static Scene mj2(B b) {
    auto media = child(child(child(b, "moov"), "trak"), "mdia");
    auto mdhd = child(media, "mdhd");
    auto scale = be(mdhd, be(mdhd, 0) >> 24 ? 20 : 12);
    auto table = child(child(media, "minf"), "stbl");
    auto desc = child(table, "stsd");
    require(scale && be(desc, 4) == 1 && text(slice(desc, 12, 4)) == "mjp2");
    auto chunks = child(table, "stco"), sizes = child(table, "stsz"), map = child(table, "stsc"),
         time = child(table, "stts");
    auto count = be(sizes, 8), common = be(sizes, 4), chunkCount = be(chunks, 4), entries = be(map, 4);
    require(count && count <= 4096 && chunkCount && chunkCount <= count && entries && entries <= chunkCount &&
            be(map, 8) == 1);
    auto data = child(b, "mdat");
    std::vector<B> frames;
    size_t previous = size_t(data.data() - b.data()), end = previous + data.size();
    for (unsigned j = 0, k = 0; j < chunkCount; ++j) {
        if (k + 1 < entries && be(map, 20 + k * 12) == j + 1)
            ++k;
        auto n = be(map, 12 + k * 12);
        require(n && n <= count - frames.size() && be(map, 16 + k * 12) == 1);
        size_t pos = be(chunks, 8 + j * 4);
        require(pos >= previous && pos < end);
        for (unsigned l = 0; l < n; ++l) {
            auto len = common ? common : be(sizes, 12 + 4 * frames.size());
            require(len && len <= end - pos);
            auto sample = b.subspan(pos, len);
            pos += len;
            if (!has_j2k_signature(sample))
                sample = child(sample, "jp2c");
            require(has_j2k_signature(sample));
            frames.push_back(sample);
        }
        previous = pos;
    }
    require(frames.size() == count);
    std::vector<unsigned> delays;
    std::vector<std::uint64_t> times;
    auto runs = be(time, 4);
    require(runs <= count);
    for (unsigned i = 0; i < runs; ++i) {
        unsigned n = be(time, 8 + 8 * i), delta = be(time, 12 + 8 * i);
        require(delta && n && n <= count - delays.size());
        times.insert(times.end(),n,std::clamp<std::uint64_t>(
            (std::uint64_t(delta)*1000000000+scale/2)/scale,1000000,60000000000ULL));
        delays.insert(delays.end(), n,
                      unsigned(std::clamp<uint64_t>((uint64_t(delta) * 1000 + scale / 2) / scale, 1, 60000)));
    }
    require(delays.size() == count);
    auto [w, h] = j2k_size(frames.front());
    Scene s{{"MJ2", w, h}};
    s.frames = count;
    s.durationNS=std::move(times);
    s.draw = [frames = std::move(frames), w, h](unsigned index, unsigned edge) {
        auto frame = frames.at(index);
        require(j2k_size(frame) == std::pair{w, h});
        return decode_j2k(frame, edge);
    };
    s.delay = [d = std::move(delays)](unsigned i) { return d.at(i); };
    return s;
}
} // namespace cpv::scene
