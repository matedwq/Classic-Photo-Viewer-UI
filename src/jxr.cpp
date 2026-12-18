// JPEG XR, ITU-T T.832 (2019), clauses 8, 9 and Annex A.
// Single-tile DC-only pictures with 8-bit monochrome or 4:4:4 RGB output.
#include "jxr.hpp"
#include <algorithm>
#include <array>
#include <cstdlib>
#include <cstring>
#include <stdexcept>
namespace cpv {
namespace {
using Bytes = std::span<const std::uint8_t>;
using Triple = std::array<int, 3>;
void expect(bool ok) {
    if (!ok)
        throw std::runtime_error("Invalid or unsupported JPEG XR data");
}
struct Bits {
    Bytes data;
    size_t pos{};
    unsigned get(unsigned n) {
        expect(n <= 32 && pos + n <= 8 * data.size());
        unsigned v = 0;
        while (n--) {
            v = v * 2 + ((data[pos / 8] >> (7 - pos % 8)) & 1);
            ++pos;
        }
        return v;
    }
    void align() { pos = (pos + 7) & ~size_t(7); }
    unsigned offset() {
        auto b = get(8);
        if (b < 251)
            return b * 256 + get(8);
        if (b == 251)
            return get(32);
        if (b == 252) {
            expect(get(32) == 0);
            return get(32);
        }
        return 0;
    }
};
struct Model {
    int bits = 8, state = 0, score = 0;
    bool short_codes = false;
    int decode(Bits &stream, bool large) {
        int level = 0;
        if (large) {
            int symbol = 0;
            if (short_codes) {
                while (symbol < 5 && !stream.get(1))
                    ++symbol;
                if (symbol == 5)
                    symbol += stream.get(1);
            } else {
                int start = stream.get(2);
                if (start)
                    symbol = start - 1;
                else if (stream.get(1))
                    symbol = 3;
                else if (stream.get(1))
                    symbol = 4;
                else
                    symbol = 5 + stream.get(1);
            }
            score += (symbol == 0) - (symbol >= 2);
            if (symbol == 6) {
                unsigned length = 4 + stream.get(4);
                if (length == 19)
                    length += stream.get(2);
                if (length == 22)
                    length += stream.get(3);
                expect(length <= 21);
                level = 1 + (1 << length) + stream.get(length);
            } else {
                constexpr int base[]{1, 2, 3, 5, 9, 13}, extra[]{0, 0, 1, 2, 2, 2};
                level = base[symbol] + stream.get(extra[symbol]);
            }
        }
        expect(level < (1 << (22 - bits)));
        int v = (level << bits) + stream.get(bits);
        return v && stream.get(1) ? -v : v;
    }
    void update(int activity, bool adapt) {
        int delta = (activity - 70) >> 2;
        if (delta <= -8)
            state += std::max(-16, delta + 4);
        if (delta >= 8)
            state += std::min(15, delta - 4);
        if (state < -8) {
            if (bits) {
                --bits;
                state = 0;
            } else
                state = -8;
        } else if (state > 8) {
            if (bits < 15) {
                ++bits;
                state = 0;
            } else
                state = 8;
        }
        if (adapt) {
            if ((short_codes && score < -8) || (!short_codes && score > 8)) {
                score = 0;
                short_codes = !short_codes;
            }
            score = std::clamp(score, -64, 64);
        }
    }
};
int flags(Bits &bits) {
    if (bits.get(1))
        return bits.get(1) ? 4 : 0;
    if (bits.get(1))
        return bits.get(1) ? 7 : 5;
    if (bits.get(1))
        return 1;
    if (bits.get(1))
        return 3;
    return bits.get(1) ? 2 : 6;
}
int multiplier(int q, bool scaled, bool y) {
    if (!q)
        return 1;
    if (scaled)
        return (q < 16 ? q : (16 + q % 16) << ((q >> 4) - 1)) << y;
    if (q < 32)
        return (q + 3) >> 2;
    if (q < 48)
        return (17 + q % 16) >> 1;
    return (16 + q % 16) << ((q >> 4) - 3);
}
// In the absence of AC coefficients, only the two rounded butterflies
// contribute. Preserve the rounding for each output position.
int inverse(int v, int x, int y) {
    int a = (v + 1) >> 1;
    int b = x % 3 == 0 && y % 3 == 0 ? v - a : a;
    return (b >> 1) + (x < 2 && y < 2 ? (b & 1) : 0);
}
void block(Image &out, unsigned x, unsigned y, Triple dc, bool scaled, bool reduced) {
    for (int j = 0; j < 16 && y + j < out.height; ++j)
        for (int i = 0; i < 16 && x + i < out.width; ++i) {
            auto sample = [&](unsigned c) {
                int v = inverse(dc[c], i / 4, j / 4);
                if (scaled && c)
                    v *= 2;
                return inverse(v, i % 4, j % 4);
            };
            int l = sample(0), u = sample(1), v = sample(2);
            int g = l - ((-u) >> 1), r = g - u - ((v + 1) >> 1);
            auto byte = [&](int value) {
                return std::uint8_t(std::clamp(128 + (scaled ? (value + 3) >> 3 : value), 0, 255));
            };
            auto p = out.pixels.data() + 4 * ((y + j) * out.width + x + i);
            p[0] = byte(r + v);
            p[1] = byte(g);
            p[2] = byte(r);
            p[3] = 255;
            if (reduced)
                return;
        }
}
} // namespace
ExtraImageInfo read_jxr(Bytes file, Image *image, bool *preview) {
    auto le = [&](size_t p, unsigned n = 4) {
        expect(p <= file.size() && n <= file.size() - p);
        unsigned value = 0;
        while (n)
            value = value * 256 + file[p + --n];
        return value;
    };
    expect(le(0) == 0x01bc4949);
    size_t ifd = le(4);
    unsigned count = le(ifd, 2);
    expect(count && count <= 1024);
    unsigned offset = 0, size = 0, width = 0, height = 0;
    for (unsigned i = 0; i < count; ++i) {
        size_t p = ifd + 2 + i * 12;
        unsigned tag = le(p, 2);
        if (tag == 0xbcc2 || tag == 0xbcc3)
            expect(false);
        if (tag != 0xbc80 && tag != 0xbc81 && tag != 0xbcc0 && tag != 0xbcc1)
            continue;
        unsigned &field = tag == 0xbc80 ? width : tag == 0xbc81 ? height : tag == 0xbcc0 ? offset : size;
        expect(!field && le(p + 2, 2) == 4 && le(p + 4) == 1);
        field = le(p + 8);
        expect(field != 0);
    }
    expect(offset <= file.size() && size <= file.size() - offset && size >= 20 && width && height &&
           width <= 65536 && height <= 65536 && std::uint64_t(width) * height <= 64 * 1024 * 1024);
    auto stream = file.subspan(offset, size);
    expect(!std::memcmp(stream.data(), "WMPHOTO\0", 8));
    Bits bits{stream, 64};
    expect(bits.get(8) == 0x11);
    auto options = bits.get(8), word = bits.get(8), fmt = bits.get(8);
    expect(!(options & 0xb8) && (options & 3) != 3 && !(word & 0x2b) && (fmt == 0x71 || fmt == 1));
    unsigned length = word & 128 ? 16 : 32;
    expect(bits.get(length) == width - 1 && bits.get(length) == height - 1);
    bool rgb = fmt == 0x71;
    expect(bits.get(3) == (rgb ? 3u : 0u));
    bool scaled = bits.get(1);
    auto bands = bits.get(4);
    expect(bands <= 3);
    // Only a separately indexed DC packet is independently decodable.
    // Never represent it as a full image when detail bands are present.
    bool reduced = bands != 3;
    if (reduced)
        expect((options & 0x44) == 0x44 && (!image || preview));
    else
        expect(!(options & 3));
    if (preview)
        *preview = reduced;
    if (rgb)
        expect(bits.get(8) == 0);
    expect(bits.get(1));
    unsigned mode = rgb ? bits.get(2) : 0;
    expect(mode <= 2);
    Triple scale{};
    for (unsigned i = 0; i <= mode; ++i)
        scale[i] = int(bits.get(8));
    for (int i = 2; i >= 0; --i)
        scale[i] = multiplier(scale[std::min(unsigned(i), mode)], scaled, !i);
    for (unsigned band = 1; band <= 2 && band < 4 - bands; ++band) {
        expect(bits.get(2) == 1);
        unsigned type = rgb ? bits.get(2) : 0;
        expect(type <= 2);
        bits.get(8 * (type + 1));
    }
    bits.align();
    unsigned next = 0;
    if (options & 4) {
        expect(bits.get(16) == 1 && bits.offset() == 0);
        for (unsigned j = 1; j < 4 - bands; ++j) {
            unsigned pos = bits.offset();
            if (j == 1)
                next = pos;
            expect(pos <= size);
        }
    }
    auto profile = bits.offset();
    expect(profile <= size);
    bits.pos += 8 * size_t(profile);
    if (reduced) {
        expect(next >= 4 && bits.pos / 8 <= size && next < size - bits.pos / 8);
        bits.data = stream.first(bits.pos / 8 + next);
    }
    expect(bits.get(24) == 1);
    bits.get(8);
    if (image) {
        unsigned w = reduced ? (width + 15) / 16 : width, h = reduced ? (height + 15) / 16 : height;
        *image = {w, h, std::vector<std::uint8_t>(size_t(w) * h * 4)};
        std::vector<Triple> top((width + 15) / 16);
        Model luma, chroma;
        for (unsigned y = 0; y < height; y += 16) {
            Triple prev{}, left{};
            for (unsigned x = 0; x < top.size(); ++x) {
                int code = rgb ? flags(bits) : 4 * int(bits.get(1));
                Triple current{luma.decode(bits, code & 4), 0, 0};
                if (rgb) {
                    current[1] = chroma.decode(bits, code & 2);
                    current[2] = chroma.decode(bits, code & 1);
                }
                bool adapt = x % 16 == 0 || x + 1 == top.size();
                luma.update(240 * bool(code & 4), adapt);
                chroma.update(120 * (bool(code & 2) + bool(code & 1)), adapt);
                auto strength = [&](Triple a) {
                    return 2 * std::abs(a[0] - prev[0]) + std::abs(a[1] - prev[1]) + std::abs(a[2] - prev[2]);
                };
                int h = strength(left), v = strength(top[x]);
                Triple pixels{};
                for (int i = 0; i < 3; ++i) {
                    int a = left[i], b = top[x][i];
                    current[i] += !y ? a : !x ? b : h * 4 < v ? b : v * 4 < h ? a : (a + b) >> 1;
                    auto value = std::int64_t(current[i]) * scale[i];
                    expect(std::abs(value) < (1 << 24));
                    pixels[i] = int(value);
                }
                prev = top[x];
                top[x] = left = current;
                block(*image, reduced ? x : x * 16, reduced ? y / 16 : y, pixels, scaled, reduced);
            }
        }
    }
    return {"JXR", width, height};
}
} // namespace cpv
