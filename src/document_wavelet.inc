// IW44 color layers. Reconstruct only the resolution needed for the page.
struct Wave {
    U width, height, cols, sliceIndex = 0;
    std::vector<int16_t> blocks;
    uint8_t bandContext{}, bucketContext[10][8]{}, newContext[16]{}, updateContext{};
    Wave(U w, U h) : width(w), height(h), cols((w + 31) / 32), blocks(size_t(cols) * ((h + 31) / 32) * 1024) {}
    void decode(ZP &code) {
        constexpr U start[] = {0, 1, 2, 3, 4, 8, 12, 16, 32, 48, 64};
        constexpr U exps[] = {14, 15, 15, 16, 16, 16, 17, 17, 17, 18, 18, 18, 19, 18, 18, 19};
        U band = sliceIndex % 10, cycle = sliceIndex++ / 10;
        U first = start[band], count = start[band + 1] - first;
        int step[16];
        bool needed = false;
        for (U j = 0; j < 16; j++) {
            U id = band ? 6 + band : (j < 4 ? j : 3 + j / 4);
            int n = (1 << exps[id]) >> cycle;
            needed |= (step[j] = n >= 32768 ? 0 : n) != 0;
        }
        if (!needed)
            return;
        for (size_t off = 0; off < blocks.size(); off += 1024) {
            auto block = blocks.data() + off;
            uint16_t active[16]{}, pending[16]{};
            bool any = false;
            for (U i = 0; i < count; i++) {
                auto b = block + 16 * (first + i);
                for (U j = 0; j < 16; j++)
                    if (step[j]) {
                        if (b[j])
                            active[i] |= uint16_t(1 << j);
                        else
                            pending[i] |= uint16_t(1 << j);
                    }
                any |= active[i] != 0;
            }
            if (count == 16 && !any && !code.read(bandContext))
                continue;
            for (U i = 0; i < count; i++)
                if (pending[i]) {
                    U parents = 0;
                    if (band)
                        for (U j = 0; j < 4; j++)
                            parents += block[4 * (first + i) + j] != 0;
                    if (!code.read(bucketContext[band][(any ? 4 : 0) + std::min(3u, parents)]))
                        pending[i] = 0;
                }
            for (U i = 0; i < count; i++)
                if (pending[i]) {
                    U remaining = std::popcount(pending[i]);
                    auto b = block + 16 * (first + i);
                    for (U j = 0; j < 16; j++)
                        if (pending[i] & (1 << j)) {
                            U ctx = (active[i] ? 8 : 0) + std::min(7u, remaining);
                            if (code.read(newContext[ctx])) {
                                int v = step[j] + (step[j] >> 1) - (step[j] >> 3);
                                b[j] = int16_t(code.raw() ? -v : v);
                                remaining = 0;
                            } else if (remaining)
                                --remaining;
                        }
                }
            for (U i = 0; i < count; i++)
                if (active[i]) {
                    auto b = block + 16 * (first + i);
                    for (U j = 0; j < 16; j++)
                        if (active[i] & (1 << j)) {
                            int v = std::abs(int(b[j])), n = step[j];
                            bool high = v <= 3 * n ? code.read(updateContext) : code.raw();
                            if (v <= 3 * n)
                                v += n >> 2;
                            v = (v - (high ? 0 : n)) + (n >> 1);
                            b[j] = int16_t(b[j] < 0 ? -v : v);
                        }
                }
        }
    }
    static void inverse(int16_t *p, int n, int stride) {
        auto at = [&](int i) -> int { return i < 0 || i >= n ? 0 : p[i * stride]; };
        for (int i = 0; i < n; i += 2)
            p[i * stride] = int16_t(at(i) - ((9 * (at(i - 1) + at(i + 1)) - at(i - 3) - at(i + 3) + 16) >> 5));
        for (int i = 1; i < n; i += 2) {
            int v = i >= 3 && i + 3 < n ? (9 * (at(i - 1) + at(i + 1)) - at(i - 3) - at(i + 3) + 8) >> 4
                    : i + 1 < n         ? (at(i - 1) + at(i + 1) + 1) >> 1
                                        : at(i - 1);
            p[i * stride] = int16_t(at(i) + v);
        }
    }
    std::vector<int16_t> reconstruct(U scale) {
        U w = (width + scale - 1) / scale, h = (height + scale - 1) / scale;
        std::vector<int16_t> out(size_t(w) * h);
        for (U i = 0; i < 1024 / (scale * scale); i++) {
            U dx = 0, dy = 0;
            for (U j = 0; j < 5; j++) {
                dx = 2 * dx + ((i >> (2 * j)) & 1);
                dy = 2 * dy + ((i >> (2 * j + 1)) & 1);
            }
            for (U y = dy; y < height; y += 32)
                for (U x = dx; x < width; x += 32)
                    out[size_t(y / scale) * w + x / scale] = blocks[(size_t(y / 32) * cols + x / 32) * 1024 + i];
        }
        for (U s = 16 / scale; s; s /= 2) {
            for (U x = 0; x < w; x += s)
                inverse(out.data() + x, int((h + s - 1) / s), int(s * w));
            for (U y = 0; y < h; y += s)
                inverse(out.data() + size_t(y) * w, int((w + s - 1) / s), int(s));
        }
        for (auto &v : out)
            v = int16_t(std::clamp((int(v) + 32) >> 6, -128, 127));
        return out;
    }
};
static Image background(const Layer &l, U edge) {
    if (!l.jpeg.empty())
        return raster(l.jpeg, edge);
    check(!l.color.empty());
    auto head = l.color.front();
    auto w = be(head, 4, 2), h = be(head, 6, 2);
    dimensions(w, h);
    check((head[2] & 127) == 1 && head[3] <= 2 && head.size() >= 9);
    bool color = !(head[2] & 128);
    U delay = head[8] & 127;
    size_t pixels = size_t((w + 31) / 32) * ((h + 31) / 32) * 1024;
    check(pixels <= (color ? 12u : 24u) * 1024 * 1024);
    std::vector<Wave> channels;
    for (int i = 0; i < (color ? 3 : 1); ++i)
        channels.emplace_back(w, h);
    U step = 0, serial = 0;
    for (auto part : l.color) {
        check(part.size() >= 2 && part[0] == serial && step + part[1] <= 200);
        U p = serial++ ? 2 : 9;
        if (!part[1])
            continue;
        // An intermediate refinement can finish without emitting a byte.
        // The ZP termination bits still advance all slice contexts. Bound
        // them with the normal reader and require a following serial chunk.
        bool refinement=serial>1&&serial<l.color.size()&&p==part.size()&&
                        l.color[serial].size()>2&&l.color[serial][0]==serial;
        check(p<part.size()||refinement);
        ZP code(part.subspan(p),refinement);
        for (U i = 0; i < part[1]; ++i, ++step) {
            channels[0].decode(code);
            if (color && step >= delay) {
                channels[1].decode(code);
                channels[2].decode(code);
            }
        }
        if (code.bit + 32 < code.input.size() * 8) {
            // Short progressive chunks may terminate in a run of set padding bits.
            auto tail = code.input.subspan((code.bit + 7) / 8);
            check(std::all_of(tail.begin(), tail.end(), [](uint8_t v) { return v == 255; }));
        }
    }
    check(step > 0);
    U scale = 1;
    while (edge && scale < 16 && std::max(w, h) >= scale * 2 * edge)
        scale *= 2;
    w = (w + scale - 1) / scale;
    h = (h + scale - 1) / scale;
    auto y = channels[0].reconstruct(scale);
    std::vector<int16_t> cb, cr;
    if (color) {
        cb = channels[1].reconstruct(scale);
        cr = channels[2].reconstruct(scale);
    }
    Image im{w, h, Bytes(size_t(w) * h * 4, 255)};
    auto clip = [](int v) { return uint8_t(std::clamp(v, 0, 255)); };
    for (U j = 0; j < h; j++)
        for (U i = 0; i < w; i++) {
            U k = j * w + i;
            auto dst = im.pixels.data() + 4 * ((h - j - 1) * w + i);
            if (!color) {
                dst[0] = dst[1] = dst[2] = uint8_t(127 - y[k]);
                continue;
            }
            int luma = y[k] + 128, u = cb[k], v = cr[k];
            dst[0] = clip(luma + u + u - (u >> 2));
            dst[1] = clip(luma - ((u + 3 * v) >> 2));
            dst[2] = clip(luma + v + (v >> 1));
        }
    return im;
}
