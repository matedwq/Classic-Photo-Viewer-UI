// DWA consists of independent lossless, DC, AC and byte-run streams.
// All lengths and coefficient counts are validated before allocation.
namespace dwa_detail {
struct Band {
    const Channel *channel{};
    unsigned method{}, component{};
    Str prefix;
};
struct Rule {
    Str suffix;
    unsigned flags, type;
};
struct Streams {
    Bytes raw, runs, dc;
    Words ac;
    Size ai{}, di{};
    std::vector<Rule> rules;
    Streams(B encoded, Size pixels, Size length, unsigned channels) {
        Reader r{encoded};
        auto version = r.u64(true), plain = r.u64(true), stored = r.u64(true), acBytes = r.u64(true),
             dcBytes = r.u64(true);
        auto runBytes = r.u64(true), runSize = r.u64(true), expanded = r.u64(true);
        auto nAC = r.u64(true), nDC = r.u64(true), compression = r.u64(true);
        require(version <= 2 && plain <= length && expanded <= length - plain && compression <= 1 &&
                runSize <= 2 * expanded + 1);
        require(nDC <= pixels * channels && nDC <= length && nAC <= 63 * nDC &&
                    nAC <= std::min<Size>(32u << 20, 4 * length),
                "DWA coefficients");
        if (version == 2) {
            unsigned size = r.u16(true);
            require(size >= 2);
            Reader list{r.take(size - 2)};
            while (!list.data.empty()) {
                require(rules.size() < 512);
                auto key = name(list);
                auto flags = list.byte(), type = list.byte();
                rules.push_back({key, flags, type});
            }
        }
        if (plain)
            raw = deflate::inflate_zlib(r.take(stored), plain);
        else
            require(!stored);
        if (nAC) {
            auto data = r.take(acBytes);
            if (!compression)
                ac = huffman(data, nAC);
            else {
                auto bytes = deflate::inflate_zlib(data, nAC * 2);
                ac.resize(nAC);
                for (Size i = 0; i < nAC; ++i)
                    ac[i] = std::uint16_t(word(bytes, i * 2, true));
            }
        } else
            require(!acBytes);
        if (nDC)
            dc = predict(deflate::inflate_zlib(r.take(dcBytes), nDC * 2));
        else
            require(!dcBytes);
        if (expanded) {
            auto bytes = deflate::inflate_zlib(r.take(runBytes), runSize);
            Reader in{bytes};
            runs.reserve(expanded);
            while (!in.data.empty()) {
                unsigned k = in.byte(), n = k >= 128 ? 256 - k : k + 1;
                require(n <= expanded - runs.size());
                if (k < 128)
                    runs.insert(runs.end(), n, Byte(in.byte()));
                else {
                    auto literal = in.take(n);
                    runs.insert(runs.end(), literal.begin(), literal.end());
                }
            }
            require(runs.size() == expanded);
        } else
            require(!runBytes && !runSize);
        require(r.data.size() <= 1, "DWA padding");
    }
    Band classify(const Channel &ch) const {
        auto dot = ch.name.rfind('.') + 1;
        auto suffix = ch.name.substr(dot);
        Band band{&ch, 0, 0, ch.name.substr(0, dot)};
        if (rules.empty()) {
            if (ch.type) {
                if (suffix == "R" || suffix == "red")
                    band.component = 1;
                if (suffix == "G" || suffix == "green")
                    band.component = 2;
                if (suffix == "B" || suffix == "blue")
                    band.component = 3;
                if (band.component || suffix == "Y" || suffix == "RY" || suffix == "BY")
                    band.method = 1;
            }
            if (suffix == "A" || suffix == "alpha")
                band.method = 2;
        } else
            for (auto rule : rules) {
                if (ch.type != rule.type || suffix.size() != rule.suffix.size())
                    continue;
                auto same = [&](char a, char b) {
                    auto lower = [](char c) { return c >= 'A' && c <= 'Z' ? int(c) + 32 : int(c); };
                    return (rule.flags & 1) ? lower(a) == lower(b) : a == b;
                };
                if (!std::equal(suffix.begin(), suffix.end(), rule.suffix.begin(), same))
                    continue;
                band.method = (rule.flags >> 2) & 3;
                band.component = rule.flags >> 4;
                break;
            }
        require(band.method <= 2 && band.component <= 3 && (band.method != 1 || ch.type != 0));
        return band;
    }
    // Orthonormal, separable inverse transform with a constant-block fast path.
    void block(float *out, Size base, bool needed) {
        static constexpr unsigned zig[]{0,  1,  8,  16, 9,  2,  3,  10, 17, 24, 32, 25, 18, 11, 4,  5,
                                        12, 19, 26, 33, 40, 48, 41, 34, 27, 20, 13, 6,  7,  14, 21, 28,
                                        35, 42, 49, 56, 57, 50, 43, 36, 29, 22, 15, 23, 30, 37, 44, 51,
                                        58, 59, 52, 45, 38, 31, 39, 46, 53, 60, 61, 54, 47, 55, 62, 63};
        float f[64]{};
        f[0] = halfValue(word(dc, base * 2, true));
        unsigned last = 0;
        for (unsigned k = 1; k < 64;) {
            require(ai < ac.size(), "DWA AC index");
            unsigned q = ac[ai++];
            if (q == 0xff00)
                break;
            if (q >= 0xff00) {
                k += q & 255;
                require(k <= 64);
                continue;
            }
            last = std::max(last, zig[k]);
            f[zig[k++]] = halfValue(q);
        }
        if (!needed)
            return;
        if (!last) {
            std::fill_n(out, 64, f[0] * .125f);
            return;
        }
        static const auto basis = [] {
            std::array<float, 64> v{};
            for (int x = 0; x < 8; ++x)
                for (int i = 0; i < 8; ++i)
                    v[x * 8 + i] =
                        float((i ? .5 : .35355339059327376) * std::cos((2 * x + 1) * i * .19634954084936208));
            return v;
        }();
        float t[64];
        unsigned rows = last / 8 + 1;
        for (unsigned j = 0; j < rows; ++j)
            for (unsigned x = 0; x < 8; ++x) {
                float s = 0;
                for (unsigned i = 0; i < 8; ++i)
                    s += basis[x * 8 + i] * f[j * 8 + i];
                t[8 * j + x] = s;
            }
        for (unsigned y = 0; y < 8; ++y)
            for (unsigned x = 0; x < 8; ++x) {
                float s = 0;
                for (unsigned i = 0; i < rows; ++i)
                    s += basis[y * 8 + i] * t[i * 8 + x];
                out[y * 8 + x] = s;
            }
    }
};
unsigned curve(float x, bool linear) {
    auto code = toHalf(x);
    if (linear)
        return code;
    static const auto table = [] {
        std::array<std::uint16_t, 32768> t{};
        for (unsigned i = 0; i < 31744; ++i) {
            double a = halfValue(i);
            t[i] =
                std::uint16_t(toHalf(float(a <= 1 ? std::pow(a, 2.2) : std::exp(2.2 * std::min(6., a - 1)))));
        }
        return t;
    }();
    return table[code & 32767] | (code & 32768);
}
} // namespace dwa_detail
Bytes dwa(B encoded, const Header &hdr, unsigned w, unsigned h, std::span<const int> xs,
          std::span<const int> ys) {
    using namespace dwa_detail;
    Size pixels = Size(w) * h, len = pixels * hdr.stride;
    unsigned nx = (w + 7) / 8, ny = (h + 7) / 8;
    Size count = Size(nx) * ny;
    Streams streams(encoded, count, len, unsigned(hdr.channels.size()));
    Reader raw{streams.raw}, runs{streams.runs};
    std::vector<Band> bands;
    Bytes result(len);
    for (auto &c : hdr.channels) {
        auto band = streams.classify(c);
        if (band.method == 1) {
            bands.push_back(band);
            continue;
        }
        auto src = (band.method == 2 ? runs : raw).take(pixels * c.bytes);
        for (unsigned y = 0; y < h; ++y) {
            auto dst = result.data() + Size(w) * (y * hdr.stride + c.offset);
            if (!band.method)
                std::copy_n(src.data() + Size(y) * w * c.bytes, w * c.bytes, dst);
            else
                for (unsigned x = 0; x < w; ++x)
                    for (unsigned i = 0; i < c.bytes; ++i)
                        dst[x * c.bytes + i] = src[i * pixels + y * w + x];
        }
    }
    require(raw.data.empty() && runs.data.empty() && streams.dc.size() == 2 * count * bands.size(),
            "DWA channel allocation");
    auto group = [&](std::array<const Channel *, 3> ch, unsigned n) {
        float values[3][64];
        for (unsigned j = 0; j < ny; ++j)
            for (unsigned i = 0; i < nx; ++i) {
                auto used = [](std::span<const int> axis, unsigned offset) {
                    auto block = axis.subspan(offset, std::min<Size>(8, axis.size() - offset));
                    return std::any_of(block.begin(), block.end(), [](int v) { return v >= 0; });
                };
                bool needed = used(xs, i * 8) && used(ys, j * 8);
                for (unsigned k = 0; k < n; ++k)
                    streams.block(values[k], streams.di + k * count + j * nx + i, needed);
                if (!needed)
                    continue;
                for (unsigned y = 0; y < 8 && 8 * j + y < h; ++y)
                    for (unsigned x = 0; x < 8 && 8 * i + x < w; ++x) {
                        if (xs[8 * i + x] < 0 || ys[8 * j + y] < 0)
                            continue;
                        float v[3]{};
                        for (unsigned k = 0; k < n; ++k)
                            v[k] = values[k][8 * y + x];
                        if (n == 3) {
                            float l = v[0], u = v[1], red = v[2];
                            v[0] = l + 1.5748f * red;
                            v[1] = l - .187324f * u - .468124f * red;
                            v[2] = l + 1.8556f * u;
                        }
                        for (unsigned k = 0; k < n; ++k) {
                            auto &c = *ch[k];
                            auto pos =
                                Size(w) * ((8 * j + y) * hdr.stride + c.offset) + (8 * i + x) * c.bytes;
                            auto bits = curve(v[k], n == 1 && c.linear);
                            if (c.type == 2)
                                bits = std::bit_cast<unsigned>(halfValue(bits));
                            for (unsigned m = 0; m < c.bytes; ++m)
                                result[pos + m] = Byte(bits >> (8 * m));
                        }
                    }
            }
        streams.di += count * n;
    };
    for (auto &band : bands)
        if (band.channel && band.component == 1) {
            Band *green = nullptr, *blue = nullptr;
            for (auto &b : bands)
                if (b.prefix == band.prefix && b.channel) {
                    if (b.component == 2)
                        green = &b;
                    if (b.component == 3)
                        blue = &b;
                }
            if (green && blue) {
                group({band.channel, green->channel, blue->channel}, 3);
                band.channel = green->channel = blue->channel = nullptr;
            }
        }
    for (auto &b : bands)
        if (b.channel)
            group({b.channel, nullptr, nullptr}, 1);
    require(streams.ai == streams.ac.size(), "DWA AC trailing data");
    return result;
}
