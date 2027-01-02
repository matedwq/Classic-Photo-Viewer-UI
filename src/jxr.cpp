// JPEG XR, ITU-T T.832 (2019), clauses 8, 9 and Annex A.
// Integer, fixed-point and floating-point monochrome, CMYK or RGB, including subsampled color and alpha.
#include "jxr.hpp"
#include "professional_internal.hpp"
#include "build_architecture.hpp"
#if defined(CPV_ARM64)
#include "arch/arm64/neon.hpp"
#else
#include "build_architecture.hpp"
#if defined(CPV_ARM64)
#include "arch/arm64/neon.hpp"
#else
#include <emmintrin.h>
#endif
#endif
#include <algorithm>
#include "heif_icc.hpp"
#include "heif_direct.hpp"
#include <array>
#include <bit>
#include <cstdlib>
#include <cmath>
#include <cstring>
#include <stdexcept>
namespace cpv {
namespace {
using Bytes = std::span<const std::uint8_t>;
using Components = std::array<int, 4>;
void expect(bool ok) {
    if (!ok)
        throw std::runtime_error("Invalid or unsupported JPEG XR data");
}
struct Bits {
    Bytes data;
    size_t pos{};
    unsigned bit() {
        expect(pos / 8 < data.size());
        const auto at = pos++;
        return (data[at / 8] >> (7 - at % 8)) & 1;
    }
    unsigned get(unsigned n) {
        expect(n <= 32 && pos + n <= 8 * data.size());
        // Unaligned word load for up to 32 bits. Keep the exact tail reader
        // and split the right shift so that a zero-bit read is defined.
        if (pos / 8 + 8 <= data.size()) {
            std::uint64_t word;
            std::memcpy(&word, data.data() + pos / 8, 8);
            if constexpr (std::endian::native == std::endian::little)
                word = std::byteswap(word);
            word <<= pos % 8;
            pos += n;
            return unsigned((word >> 32) >> (32 - n));
        }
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
    int magnitude(Bits &stream) {
        int level = 0;
        int symbol = 0;
        if (short_codes) {
            while (symbol < 5 && !stream.bit())
                ++symbol;
            if (symbol == 5)
                symbol += stream.bit();
        } else {
            int start = stream.get(2);
            if (start)
                symbol = start - 1;
            else if (stream.bit())
                symbol = 3;
            else if (stream.bit())
                symbol = 4;
            else
                symbol = 5 + stream.bit();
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
        return level;
    }
    int decode(Bits &stream, bool large) {
        int level = large ? magnitude(stream) : 0;
        expect(level < (1 << (22 - bits)));
        int v = (level << bits) + stream.get(bits);
        return v && stream.bit() ? -v : v;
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
        if (adapt)
            adapt_code();
    }
    void adapt_code() {
        if ((short_codes && score < -8) || (!short_codes && score > 8)) {
            score = 0;
            short_codes = !short_codes;
        }
        score = std::clamp(score, -64, 64);
    }
};
using Block = std::array<int, 16>;
using Macro = std::array<Block, 4>;
// T.832 Tables 80 and 82. Codes include a sentinel high bit.
template <size_t N> int symbol(Bits &bits, const unsigned (&words)[N]) {
    unsigned v = 1;
    for (int i = 0; i < 8; ++i) {
        v = v * 2 + bits.bit();
        for (size_t j = 0; j < N; ++j)
            if (words[j] == v)
                return int(j);
    }
    throw std::runtime_error("Invalid JPEG XR symbol");
}
// Each adaptive code has at most eight bits. The sentinel marks its
// length. Expand all suffixes at compile time, retaining the exact bit
// reader for the final byte of a packet.
template <size_t N, size_t M> struct Prefixes {
    std::uint8_t entries[N][256]{};
    consteval Prefixes(const unsigned (&words)[N][M]) {
        static_assert(M <= 16);
        for (unsigned i = 0; i < N; ++i)
            for (unsigned j = 0; j < M; ++j) {
                const unsigned n = std::bit_width(words[i][j]) - 1;
                const unsigned first = (words[i][j] - (1u << n)) << (8 - n);
                for (unsigned k = first; k < first + (256u >> n); ++k)
                    entries[i][k] = std::uint8_t(n * 16 + j);
            }
    }
};
struct Selection {
    int index = 1, a = 0, b = 0;
    template <size_t N, size_t M>
    int read(Bits &bits, const unsigned (&words)[N][M], const Prefixes<N,M> &table, const int (&delta)[M][N - 1]) {
        int v;
        const auto i = bits.pos / 8;
        if (i + 1 < bits.data.size()) {
            std::uint16_t pair;
            std::memcpy(&pair, bits.data.data() + i, 2);
            if constexpr (std::endian::native == std::endian::little)
                pair = std::byteswap(pair);
            const unsigned prefix = (pair >> (8 - bits.pos % 8)) & 255;
            auto code = table.entries[index][prefix];
            expect(code != 0);
            bits.pos += code >> 4;
            v = code & 15;
        } else {
            v = symbol(bits, words[index]);
        }
        a += delta[v][std::max(0, index - 1)];
        b += delta[v][std::min(int(N) - 2, index)];
        return v;
    }
    void adapt(int last) {
        int step = a < -8 && index ? -1 : b > 8 && index < last ? 1 : 0;
        index += step;
        a = step ? 0 : std::clamp(a, -64, 64);
        b = step ? 0 : std::clamp(b, -64, 64);
    }
};
struct Scan {
    Block order{0, 4, 1, 5, 8, 2, 9, 6, 12, 3, 10, 13, 7, 14, 11, 15}, hits{};
    void reset() {
        for (int i = 1; i < 16; ++i)
            hits[i] = 34 - i * 2;
    }
    void write(Block &out, int pos, int value) {
        expect(pos >= 1 && pos <= 15);
        out[order[pos]] = value;
        if (++hits[pos] > hits[pos - 1] && pos > 1) {
            std::swap(hits[pos], hits[pos - 1]);
            std::swap(order[pos], order[pos - 1]);
        }
    }
};
struct Codes {
    Selection first[2], following[2][2];
    Model levels[2];
    void adapt() {
        for (auto &c : first)
            c.adapt(4);
        for (auto &pair : following)
            for (auto &c : pair)
                c.adapt(3);
        for (auto &c : levels)
            c.adapt_code();
    }
    int run(Bits &bits, int maximum) {
        expect(maximum >= 1);
        if (maximum < 5) {
            int n = 1;
            while (n < maximum && !bits.bit())
                ++n;
            return n;
        }
        int code = 0;
        while (code < 3 && !bits.bit())
            ++code;
        if (code == 3)
            code += bits.bit();
        constexpr int start[]{1, 2, 3, 5, 7, 1, 2, 3, 5, 7, 1, 2, 3, 4, 5};
        constexpr int extra[]{0, 0, 1, 1, 3, 0, 0, 1, 1, 2, 0, 0, 0, 0, 1};
        code += maximum < 7 ? 10 : maximum < 11 ? 5 : 0;
        return start[code] + bits.get(extra[code]);
    }
    int read(Bits &bits, bool chroma, Block &out, Scan &scan, int start=1) {
        static constexpr unsigned firstCodes[5][12] = {{33, 65, 128, 129, 36, 10, 37, 3, 38, 17, 39, 11},
                                                {18, 34, 64, 65, 19, 10, 35, 7, 11, 12, 33, 13},
                                                {7, 9, 128, 129, 33, 10, 130, 11, 12, 13, 131, 17},
                                                {9, 7, 128, 33, 34, 10, 129, 11, 35, 12, 65, 13},
                                                {10, 3, 129, 17, 130, 11, 256, 18, 131, 19, 257, 33}};
        static constexpr Prefixes firstCodesTable(firstCodes);
        static constexpr int firstDelta[12][4] = {{1, 2, -1, 0},  {1, 2, 1, 1},  {1, -1, 0, 0},  {1, -1, 2, 1},
                                           {1, -1, 0, -2}, {0, 0, 0, 0},  {0, -2, 0, -1}, {-1, -1, 0, -1},
                                           {2, 0, -2, -2}, {1, 0, 0, -1}, {0, -2, 1, -2}, {0, -1, 1, -2}};
        static constexpr unsigned nextCodes[4][6] = {
            {3, 32, 9, 33, 5, 17}, {5, 16, 6, 17, 7, 9}, {16, 17, 5, 6, 7, 9}, {32, 33, 5, 3, 17, 9}};
        static constexpr Prefixes nextCodesTable(nextCodes);
        static constexpr int nextDelta[6][3] = {{-1, -2, -1}, {1, 0, -1}, {1, 0, 0}, {1, 2, 1}, {0, 0, -2}, {1, 0, 0}};
        int code = first[chroma].read(bits, firstCodes, firstCodesTable, firstDelta);
        int next = code >> 2, context = code & next & 1;
        auto level = [&](bool large) {
            bool negative = bits.bit();
            int value = large ? 1 + levels[context].magnitude(bits) : 1;
            return negative ? -value : value;
        };
        int value = level(code & 2);
        int pos = start + ((code & 1) ? 0 : run(bits, 15 - start)), count = 1;
        auto write = [&](int slot, int v) {
            if (start == 1)
                scan.write(out, slot, v);
            else
                out[slot - start] = v;
        };
        write(pos, value);
        while (next) {
            ++pos;
            if (next == 2)
                pos += run(bits, 15 - pos);
            expect(pos <= 15);
            if (pos < 14)
                code = following[chroma][context].read(bits, nextCodes, nextCodesTable, nextDelta);
            else if (pos == 15)
                code = bits.bit();
            else if (!bits.bit())
                code = 0;
            else if (!bits.bit())
                code = 2;
            else
                code = 1 + 2 * bits.bit();
            next = code >> 1;
            context &= next;
            write(pos,level(code & 1));
            ++count;
        }
        return count;
    }
};
struct Lowpass {
    Model model[2]{{4}, {4}};
    Codes codes;
    Scan scan;
    int zero = 1, all = 1;
    Macro read(Bits &b, bool rgb, bool ink, unsigned x, bool adapt, unsigned sub) {
        if (x % 16 == 0)
            scan.reset();
        int flags = 0;
        if (ink) {
            for(int c=0;c<4;++c)flags|=int(b.bit())<<c;
        } else if (!rgb)
            flags = b.bit();
        else if (zero <= 0 || all < 0) {
            if(sub){
                while(flags<3&&b.bit())++flags;
            }else if (b.bit()) {
                flags = 2 + b.bit() * 4;
                if (flags == 2 && !b.bit())
                    flags = 1;
                else if (flags == 6 && !b.bit())
                    flags = 4 + b.bit();
                else
                    flags += b.bit();
            }
            if (all < zero)
                flags = (sub?3:7) - flags;
        } else
            flags = b.get(sub?2:3);
        zero = std::clamp(zero + 1 - 4 * (flags == 0), -8, 7);
        all = std::clamp(all + 1 - 4 * (flags == (sub?3:7)), -8, 7);
        Macro output{};
        int count[2]{};
        for (int k = 0; k < (ink ? 4 : rgb ? 3 : 1); ++k) {
            bool c = k != 0;
            if (sub && c) {
                // T.832 8.7.16: interleaved U/V lowpass coefficients use
                // a fixed scan, separate from the adaptive luma scan.
                constexpr int transpose[]{0, 2, 1, 3, 4, 6, 5, 7};
                constexpr int remap[]{4, 1, 2, 3, 5, 6, 7};
                int blocks = sub == 1 ? 4 : 8;
                if (flags & 2) {
                    Block packed{};
                    count[1] = codes.read(b, true, packed, scan, sub == 1 ? 10 : 2);
                    for (int j = 0; j < 2 * (blocks - 1); ++j)
                        output[1 + (j & 1)][transpose[remap[j / 2 + (sub == 1)]]] = packed[j];
                }
                int n = model[1].bits;
                if (n)
                    for (int j = 1; j < blocks; ++j)
                        for (int ch = 1; ch <= 2; ++ch) {
                            auto &v = output[ch][transpose[j]];
                            int extra = b.get(n);
                            expect(std::abs(v) < (1 << (22 - n)));
                            bool neg = v < 0 || (!v && extra && b.bit());
                            v = ((std::abs(v) << n) + extra) * (neg ? -1 : 1);
                        }
                break;
            }
            if (flags & (1 << k))
                count[c] += codes.read(b, c, output[k], scan);
            int n = model[c].bits;
            if (n)
                for (int j = 1; j < 16; ++j) {
                    int &coeff = output[k][(j % 4) * 4 + j / 4];
                    int extra = b.get(n);
                    expect(std::abs(coeff) < (1 << (22 - n)));
                    bool neg = coeff < 0 || (!coeff && extra && b.bit());
                    coeff = ((std::abs(coeff) << n) + extra) * (neg ? -1 : 1);
                }
        }
        model[0].update(count[0] * 12, false);
        model[1].update(count[1] * (sub==1?37:sub==2?18:ink?4:6), false);
        if (adapt)
            codes.adapt();
        return output;
    }
};
// Inverse core transform, T.832 9.9.7.
template<class T>
void core(std::array<T,16>& dst){
    constexpr int permutation[]{0, 8, 4, 13, 2, 15, 3, 14, 1, 12, 5, 9, 7, 11, 6, 10};
    std::array<T,16> q{};
    for (int i = 0; i < 16; ++i)
        q[permutation[i]] = dst[i];
    auto butterfly = [&](int i, int j, int k, int l, int round = 0) {
        T a = q[i] + q[l], b = q[j] - q[k], m = (a - b + round) >> 1;
        T prev = q[k];
        q[k] = m - q[l];
        q[l] = m - prev;
        q[i] = a - q[l];
        q[j] = b + q[k];
    };
    auto odd = [](T &a, T &b, T &c, T &d) {
        b += d;
        a -= c;
        d -= b >> 1;
        c += (a + 1) >> 1;
        a -= (b + b + b + 4) >> 3;
        b += (a + a + a + 4) >> 3;
        c -= (d + d + d + 4) >> 3;
        d += (c + c + c + 4) >> 3;
        c -= (b + 1) >> 1;
        d = ((a + 1) >> 1) - d;
        b += c;
        a -= d;
    };
    butterfly(0, 1, 4, 5, 1);
    odd(q[2], q[3], q[6], q[7]);
    odd(q[8], q[12], q[9], q[13]);
    T &a = q[10];
    T &b = q[11];
    T &c = q[14];
    T &d = q[15];
    d += a;
    c -= b;
    T u = d >> 1, v = c >> 1;
    a -= u;
    b += v;
    a -= (b + b + b + 3) >> 3;
    b += (a + a + a + 3) >> 2;
    a -= (b + b + b + 4) >> 3;
    b -= v;
    a += u;
    c += b;
    d -= a;
    b = -b;
    c = -c;
    butterfly(0, 3, 12, 15);
    butterfly(5, 6, 9, 10);
    butterfly(1, 2, 13, 14);
    butterfly(4, 7, 8, 11);
    dst = q;
}

void transform(Block &dst) {
    // With just DC, the three odd transforms vanish. The two butterfly
    // stages round differently, so a uniform fill would lose low bits.
    int ac=dst[1]|dst[4];
    if(!ac)for(unsigned i=2;i<16;++i)ac|=dst[i];
    if(!ac){
        int a=dst[0]>>1,b=dst[0]-a;
        int hi=a-(a>>1),lo=a>>1,p=b-(b>>1),q=b>>1;
        dst={hi,p,q,lo,p,p,q,q,q,q,q,q,lo,q,q,lo};
        return;
    }
    core(dst);
}

// Four independent 4x4 blocks share the scalar lifting order and rounding.
#if defined(CPV_ARM64)
#include "arch/arm64/jxr_blocks.inc"
#else
#include "arch/amd64/jxr_blocks.inc"
#endif
// Coded block patterns, T.832 8.7.17. Each bit names a 4x4 block.
struct Pattern {
    int ones = -4, zeroes = 4, state = 0;
    int predict(int p, int seed, unsigned sub) {
        if (state == 0) {
            p ^= seed & 1;
            p ^= (p << 1) & 2;
            if (sub) {
                p ^= (p & 3) << 2;
                if (sub == 2) {
                    p ^= (p & 12) << 2;
                    p ^= (p & 48) << 2;
                }
            } else {
                p ^= (p << 3) & 16;
                p ^= (p << 1) & 32;
                p ^= (p & 0x33) << 2;
                p ^= (p & 0xcc) << 6;
                p ^= (p & 0x3300) << 2;
            }
        } else if (state == 2)
            p ^= sub==1?15:sub==2?255:65535;
        int n = std::popcount(unsigned(p))*(sub==1?4:sub==2?2:1);
        ones = std::clamp(ones + n - 3, -16, 15);
        zeroes = std::clamp(zeroes + 13 - n, -16, 15);
        state = ones < 0 ? (ones < zeroes ? 1 : 2) : zeroes < 0 ? 2 : 0;
        return p;
    }
};
using Tile = std::array<std::array<Block, 16>, 4>;
struct Highpass {
    Selection groups{0}, blocks{0};
    Pattern patterns[2];
    Components left{}, above{};
    Model model[2]{{0}, {0}};
    Codes codes;
    Scan horizontal, vertical{{0, 1, 2, 5, 4, 3, 6, 9, 8, 7, 12, 15, 13, 10, 11, 14}};
    static int refine(Bits &b, int n) {
        if (n == 2) {
            constexpr unsigned values[]{4, 5, 12, 13, 14, 15};
            constexpr int masks[]{3, 5, 6, 9, 10, 12};
            return masks[symbol(b, values)];
        }
        return ((n == 1 || n == 3) ? 1 << b.get(2) : 0) ^ (n > 2 ? 15 : 0);
    }
    Components map(Bits &b, bool rgb, bool ink, unsigned x, unsigned y,unsigned sub) {
        constexpr unsigned five[2][5] = {{3, 5, 9, 16, 17}, {3, 8, 9, 10, 11}};
        static constexpr Prefixes fiveTable(five);
        constexpr int change[5][1] = {{0}, {-1}, {0}, {1}, {1}};
        constexpr unsigned nine[2][9] = {{10, 32, 18, 33, 34, 3, 11, 35, 19},
                                         {3, 9, 10, 17, 65, 11, 33, 128, 129}};
        static constexpr Prefixes nineTable(nine);
        constexpr int delta[9][1] = {{2}, {2}, {1}, {1}, {-1}, {-2}, {-2}, {-2}, {-3}};
        constexpr unsigned pair[]{3, 5, 4}, channel[]{3, 5, 8, 9};
        Components m{};
        for(int channelIndex=0;channelIndex<(ink?4:1);++channelIndex){
        int flags = refine(b, groups.read(b, five, fiveTable, change));
        for (int j = 0; j < 4; ++j)
            if (flags & (1 << j)) {
                int kind = 1 + (rgb ? blocks.read(b, nine, nineTable, delta) : blocks.read(b, five, fiveTable, change));
                int chroma = 0;
                if (kind >= 6) {
                    chroma = 1 + symbol(b, pair);
                    if (kind == 9)
                        kind += symbol(b, pair);
                    kind -= 6;
                }
                constexpr int extra[]{0, 2, 1, 2, 2, 0}, start[]{0, 4, 2, 8, 12, 1};
                constexpr int masks[]{0, 15, 3, 12, 1, 2, 4, 8, 5, 6, 9, 10, 7, 11, 13, 14};
                m[channelIndex] |= masks[start[kind] + b.get(extra[kind])] << (4 * j);
                for (int c = 1; c <= 2; ++c)
                    if (chroma & c) {
                        constexpr int shifts[]{0, 1, 4, 5};
                        if (sub == 1)
                            m[c] |= 1 << j;
                        else if (sub == 2)
                            m[c] |= shifts[1 + symbol(b, pair)] << shifts[j];
                        else
                            m[c] |= refine(b, 1 + symbol(b, channel)) << (4 * j);
                    }
            }
        }
        for (int k = 0; k < (ink ? 4 : rgb ? 3 : 1); ++k) {
            auto size = k ? sub : 0;
            int seed = x ? left[k] >> (size ? 1 : 5) : y ? above[k] >> (size == 1 ? 2 : size == 2 ? 6 : 10) : 1;
            m[k] = patterns[k != 0].predict(m[k], seed, size);
        }
        if (!x)
            above = m;
        return left = m;
    }
    void read(Tile &tile, Bits &b, Bits &flex, int trim, bool rgb, bool ink, unsigned x, unsigned y, bool adapt,
              const Macro &lp, const Components &scale, unsigned sub) {
        if (x % 16 == 0) {
            horizontal.reset();
            vertical.reset();
        }
        auto strength = [&](int step) {
            return std::abs(lp[0][step]) + std::abs(lp[0][2 * step]) + std::abs(lp[0][3 * step]) +
                   std::abs(lp[1][step]) + std::abs(lp[2][step]);
        };
        int h = strength(1), v = strength(4);
        if (sub)
            for (int k = 1; k <= 2; ++k) {
                v += std::abs(lp[k][2]) - std::abs(lp[k][4]);
                if (sub == 2) {
                    v += std::abs(lp[k][6]);
                    h += std::abs(lp[k][5]);
                }
            }
        bool west = h * 4 < v, north = v * 4 < h;
        auto masks = map(b, rgb, ink, x, y, sub);
        int count[2]{};
        for (int k = 0; k < (ink ? 4 : rgb ? 3 : 1); ++k) {
            bool c = k != 0;
            int n = model[c].bits;
            const int pitch=c&&sub?2:4;
            for (int i = 0; i < (c&&sub?sub==1?4:8:16); ++i) {
                constexpr int order[]{0, 1, 4, 5, 2, 3, 6, 7, 8, 9, 12, 13, 10, 11, 14, 15};
                int j = c&&sub?i:order[i];
                Block &block = tile[k][j];
                const bool coded = (masks[k] & (1 << i)) != 0;
                if (coded)
                    count[c] += codes.read(b, c, block, north ? vertical : horizontal);
                // Without flexbits uncoded blocks are already zero. Prediction
                // only touches three coefficients, after dequantization.
                if (coded || n > trim)
                    for (int pos = 1; pos < 16; ++pos) {
                        int p = (pos % 4) * 4 + pos / 4;
                        int &coeff = block[p];
                        int extra = n > trim ? int(flex.get(n - trim)) << trim : 0;
                        bool neg = coeff < 0 || (!coeff && extra && flex.bit());
                        expect(std::abs(coeff) < (1 << (22 - n)));
                        auto val = std::int64_t((std::abs(coeff) << n) + extra) * scale[k];
                        expect(val < (1 << 20));
                        coeff = neg ? -int(val) : int(val);
                    }
                if (west && j % pitch)
                    for (int p : {4, 8, 12})
                        block[p] += tile[k][j - 1][p];
                if (north && j >= pitch)
                    for (int p : {1, 2, 3})
                        block[p] += tile[k][j - pitch][p];
            }
        }
        model[0].update(count[0], false);
        model[1].update(sub?count[1]*(sub==1?2:1):ink?(count[1]*5)>>4:count[1] >> 1, false);
        if (adapt) {
            codes.adapt();
            groups.adapt(1);
            blocks.adapt(1);
        }
    }
};

// T.832 9.9.8. The rounding points in the lifting steps are significant.
void rotatePair(int &a, int &b) {
    a -= (b + 1) >> 1;
    b += (a + 1) >> 1;
}
void scalePair(int &a, int &b) {
    a += b;
    b = (a >> 1) - b;
    a += (3 * b) >> 3;
    b += ((3 * a) >> 4) + (a >> 7) - (a >> 10);
}
void edgeFilter(int &a, int &b, int &c, int &d) {
    auto mix = [](int &x, int &y) {
        x += y;
        y -= (x + 1) >> 1;
        scalePair(x, y);
        x += (3 * y + 4) >> 3;
        y -= x >> 1;
        x += y;
        y = -y;
    };
    mix(a, d);
    mix(b, c);
    rotatePair(c, d);
    d += (a + 1) >> 1;
    c += (b + 1) >> 1;
    a -= d;
    b -= c;
}
void interior(Block &q) {
    for (int i : {0, 1, 4, 5}) {
        int &a = q[i];
        int &b = q[i ^ 3];
        int &c = q[i ^ 12];
        int &d = q[i ^ 15];
        a += d;
        b -= c;
        int m = (a - b) >> 1;
        int t = m - c;
        c = m - d;
        d = t;
        a -= d;
        b += c;
    }
    rotatePair(q[13], q[12]);
    rotatePair(q[9], q[8]);
    rotatePair(q[7], q[3]);
    rotatePair(q[6], q[2]);
    int &u = q[10];
    int &v = q[11];
    int &w = q[14];
    int &z = q[15];
    z += u;
    w -= v;
    int s = z >> 1, t = w >> 1;
    u -= s;
    v += t;
    u -= (3 * v + 6) >> 3;
    v += (3 * u + 2) >> 2;
    u -= (3 * v + 4) >> 3;
    v -= t;
    u += s;
    w += v;
    z -= u;
    for (int i : {0, 1, 4, 5}) {
        int &a = q[i];
        int &b = q[i ^ 3];
        int &c = q[i ^ 12];
        int &d = q[i ^ 15];
        scalePair(a, d);
        b -= c;
        a += (d * 3 + 4) >> 3;
        d -= b >> 1;
        c = ((a - b) >> 1) - c;
        std::swap(c, d);
        a -= d;
        b += c;
    }
}
// Only a two-sample margin crosses a macroblock row. Filter each
// disjoint region as soon as both sides of the boundary are present.
template <int N,int H=N> void overlap(Tile *prev, Tile *cur, int columns, int channels,int first=0) {
    int width = columns * N;
    for (int k = first; k < channels; ++k) {
        auto pixel = [&](int col, int row) -> int & {
            const int x = col % N, y = row < 0 ? row + H : row;
            std::span<Tile> line(row < 0 ? prev : cur, size_t(columns));
            auto &plane = line[unsigned(col) / N][k];
            if constexpr (N == 4)
                return plane[y * 4 + x][0];
            else
                return plane[y / 4 * (N/4) + x / 4][y % 4 * 4 + x % 4];
        };
        if (!prev || !cur) {
            int y = prev ? -2 : 0;
            for (int x : {0, width - 2})
                edgeFilter(pixel(x, y), pixel(x + 1, y), pixel(x, y + 1), pixel(x + 1, y + 1));
            for (int i = y; i < y + 2; ++i)
                for (int x = 2; x < width - 2; x += 4)
                    edgeFilter(pixel(x, i), pixel(x + 1, i), pixel(x + 2, i), pixel(x + 3, i));
            if (!cur)
                continue;
        }
        for (int y = prev ? -2 : 2; y < H - 2; y += 4) {
            for (int x : {0, 1, width - 2, width - 1})
                edgeFilter(pixel(x, y), pixel(x, y + 1), pixel(x, y + 2), pixel(x, y + 3));
            for (int x = 2; x < width - 2; x += 4) {
                Block q;
                for (int i = 0; i < 16; ++i)
                    q[i] = pixel(x + i % 4, y + i / 4);
                interior(q);
                for (int i = 0; i < 16; ++i)
                    pixel(x + i % 4, y + i / 4) = q[i];
            }
        }
    }
}

int flags(Bits &bits) {
    if (bits.bit())
        return bits.bit() ? 4 : 0;
    if (bits.bit())
        return bits.bit() ? 7 : 5;
    if (bits.bit())
        return 1;
    if (bits.bit())
        return 3;
    return bits.bit() ? 2 : 6;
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
// Subsampled first-level overlap has a one-coefficient border. Filter
// the top or bottom row before putting the corner differences back.
void chromaOverlap(Tile *prev, Tile *cur, unsigned cols, unsigned sub) {
    const unsigned height = sub == 1 ? 2 : 4;
    const unsigned width = cols * 2;
    expect(cols >= 2);
    auto pair = [](int &a, int &b) {
        b += (a + 2) >> 2;
        a += ((b + 1) >> 1) + (b >> 5) + (b >> 9) + (b >> 13);
        b += (a + 2) >> 2;
    };
    auto square = [&](int &a, int &b, int &c, int &d) {
        a += d;
        b += c;
        d -= (a + 1) >> 1;
        c -= (b + 1) >> 1;
        pair(a, b);
        d += (a + 1) >> 1;
        c += (b + 1) >> 1;
        a -= d;
        b -= c;
    };
    for (unsigned k = 1; k <= 2; ++k) {
        auto at = [&](Tile *row, unsigned x, unsigned y) -> int & { return row[x / 2][k][y * 2 + x % 2][0]; };
        auto boundary = [&](Tile *top, unsigned y, Tile *bottom, unsigned t) {
            for (unsigned x : {0u, width - 1})
                pair(at(top, x, y), at(bottom, x, t));
            for (unsigned x = 1; x + 1 < width; x += 2)
                square(at(top, x, y), at(top, x + 1, y), at(bottom, x, t), at(bottom, x + 1, t));
        };
        if (prev && cur)
            boundary(prev, height - 1, cur, 0);
        else {
            auto edge = [&](unsigned x) -> int & { return at(cur ? cur : prev, x, cur ? 0 : height - 1); };
            edge(0) -= edge(1);
            edge(width - 1) -= edge(width - 2);
            for (unsigned x = 1; x + 1 < width; x += 2)
                pair(edge(x), edge(x + 1));
            edge(0) += edge(1);
            edge(width - 1) += edge(width - 2);
        }
        if (cur && sub == 2)
            boundary(cur, 1, cur, 2);
    }
}
void chromaTransform(Block &p, unsigned sub) {
    auto core = [](int &a, int &b, int &c, int &d) {
        a += d;
        b -= c;
        int m = (a - b) >> 1, old = c;
        c = m - d;
        d = m - old;
        a -= d;
        b += c;
    };
    if (sub == 2) {
        p[0] -= (p[4] + 1) >> 1;
        p[4] += p[0];
        core(p[4], p[6], p[5], p[7]);
        std::swap(p[5], p[6]);
    }
    core(p[0], p[1], p[2], p[3]);
    std::swap(p[1], p[2]);
}
// T.832 9.10.7. Extended-range camera/display samples are linear.
// Convert only the final raster to sRGB. Coverage is always linear.
struct OutputEncoding {
    unsigned ink{},kind{}, mantissa{}, bias{}, centerX{}, centerY{};
    CmykIcc profile;
    float* rgba{};
    double value(int sample,unsigned shift) const {
        if(kind==3 || kind==6)
            return std::ldexp(double(sample),int(shift)-(kind==3?13:24));
        const unsigned bits=sample<0?0u-unsigned(sample):unsigned(sample);
        const unsigned n=kind==4?10:mantissa, e=bits>>n, unit=1u<<n;
        const unsigned sig=(bits&(unit-1))+(e?unit:0);
        const int biasValue=kind==4?15:bias<128?int(bias):int(bias)-256;
        const int power=int(std::clamp(e,1u,256u))-biasValue-int(n);
        // The display surface has finite headroom. Saturate oversized
        // exponents before converting to float, preserving the sign.
        double magnitude=(kind==4 && e>=31)||power>64?1.e30:std::ldexp(double(sig),power);
        return sample<0?-magnitude:magnitude;
    }
    std::uint8_t linear(int sample,unsigned shift,bool alpha) const {
        if(sample<=0)return 0;
        const double v=value(sample,shift);
        if(v>=1) return 255;
        if(alpha)return std::uint8_t(255*v+.5);
        // Preserve rounding at sRGB boundaries. Only intervals where the
        // endpoint bytes differ need an exact transfer evaluation.
        auto encode=[](double x){
            return std::uint8_t(255*(x<=.0031308?12.92*x:1.055*std::pow(x,1/2.4)-.055)+.5);
        };
        static const auto lut=[encode]{
            std::array<std::uint8_t,8193> table{};
            for(unsigned i=0;i<table.size();i++)table[i]=encode(i/8192.);
            return table;
        }();
        unsigned i=unsigned(v*8192);
        return lut[i]==lut[i+1]?lut[i]:encode(v);
    }
};
// Specialize the common full-size 8-bit block once per macroblock row.
template<bool full8>
void block(Image &out, unsigned x, unsigned y, const Tile &grid, bool scaled, unsigned stride, bool alpha,
           unsigned left, unsigned top, unsigned depth, unsigned shift, unsigned sub, const Tile *next, bool right,
           const OutputEncoding &encoding, const Tile *prev, bool hasLeft) {
    if constexpr (full8) {
        stride = 1;
        sub = 0;
        depth = 8;
        shift = 0;
        alpha = false;
        // Work in signed 32-bit lanes through the
        // complete inverse lifting sequence. Saturate only at BGRA packing.
        if(x>=left&&y>=top&&x+16<=out.width+left&&y+16<=out.height+top){
#if defined(CPV_ARM64)
#include "arch/arm64/jxr_rgb.inc"
#else
#include "arch/amd64/jxr_rgb.inc"
#endif
            if(scaled)write.template operator()<true>();
            else write.template operator()<false>();
            return;
        }
    }
    for (unsigned j = 0; j < 16 / stride && y + j < out.height+top; ++j)
        for (unsigned i = 0; i < 16 / stride && x + i < out.width+left; ++i) {
            auto sample = [&](unsigned c) {
                if (!full8 && sub && c) {
                    unsigned u = i * stride, v = j * stride;
                    unsigned y = v >> (sub == 1);
                    // T.832 tables 180-181, vertical pass first. Preserve
                    // the preceding tile row only for shifted chroma.
                    auto vertical = [&](int x) {
                        if (x == 8 && !right) x=7;
                        if (x < 0 && !hasLeft) x=0;
                        auto at = [&](const Tile *tile,unsigned t) {
                            const auto column=unsigned(x+8)%8;
                            return tile[x<0?-1:x/8][c][t/4*2+column/4][t%4*4+column%4];
                        };
                        int a=at(&grid,y);
                        if(sub!=1) return a;
                        unsigned weight=(v&1)?4-encoding.centerY:encoding.centerY;
                        if(!weight) return a;
                        int b=(v&1)?(y!=7?at(&grid,y+1):next?at(next,0):a)
                                   :(y?at(&grid,y-1):prev?at(prev,7):a);
                        return (a*(8-int(weight))+b*int(weight)+4)>>3;
                    };
                    int a=vertical(int(u/2));
                    int weight=int(u&1?4-encoding.centerX:encoding.centerX);
                    if(!weight) return a;
                    int b=vertical(int(u/2)+(u&1?1:-1));
                    return (a*(8-weight)+b*weight+4)>>3;
                }
                return grid[c][j * stride / 4 * 4 + i * stride / 4][j * stride % 4 * 4 + i * stride % 4];
            };
            int l = sample(0), u = sample(1), v = sample(2);
            int g = l - ((-u) >> 1), r = g - u - ((v + 1) >> 1);
            auto byte = [&](int value) {
                if(!full8 && encoding.kind>2)
                    return encoding.linear(scaled?(value+3)>>3:value,shift,alpha);
                const int bias=1 << (depth-1-shift);
                const int sample=bias+(scaled ? (value+3)>>3 : value);
                return std::uint8_t((std::clamp(sample,0,2*bias-1)<<shift)>>(depth-8));
            };
            if(y+j<top||x+i<left)continue;
            auto p = out.pixels.data()+4*((y+j-top)*out.width+x+i-left);
            if(!full8 && encoding.rgba){
                auto q=encoding.rgba+(p-out.pixels.data());
                auto real=[&](int n){return float(encoding.value(scaled?(n+3)>>3:n,shift));};
                if(alpha)q[3]=encoding.kind>2?std::clamp(real(l),0.f,1.f):byte(l)/255.f;
                else {q[0]=real(r);q[1]=real(g);q[2]=real(r+v);q[3]=1;}
                continue;
            }
            if(alpha){p[3]=byte(l);continue;}
            if(!full8&&encoding.ink){
                // T.832 tables 186–188. CMYK and CMYKDIRECT have different
                // inverse transforms and different black-channel offsets.
                int c=u,m=v,yellow=sample(3),k=l;
                if(encoding.ink==4){
                    const int bias=(1<<(depth-1-shift))>>1;
                    const int offset=bias*(scaled?8:1);
                    k=yellow+(l>>1);
                    m=k-l-(u>>1);
                    c=u+m+(v>>1);
                    yellow=c-v;
                    c-=offset;m-=offset;yellow-=offset;k-=3*offset;
                }
                if(encoding.profile||depth>8){
                    auto coverage=[&](int value){
                        const int bias=1<<(depth-1-shift);
                        const int code=bias+(scaled?(value+3)>>3:value);
                        return (std::clamp(code,0,2*bias-1)<<shift)/double((1<<depth)-1);
                    };
                    const double black=coverage(k);
                    if(encoding.profile)encoding.profile.store(p,coverage(c),coverage(m),coverage(yellow),black);
                    else{
                        // Keep all ink bits through the final subtraction.
                        auto paper=[&](int value){
                            return std::uint8_t(255*(1-coverage(value))*(1-black)+.5);
                        };
                        p[0]=paper(yellow);p[1]=paper(m);p[2]=paper(c);
                    }
                    p[3]=255;
                    continue;
                }
                unsigned white=255-byte(k);
                auto subtract=[&](int value){return uint8_t(((255-byte(value))*white+127)/255);};
                p[2]=subtract(c);p[1]=subtract(m);p[0]=subtract(yellow);p[3]=255;
                continue;
            }
            p[0] = byte(r + v);
            p[1] = byte(g);
            p[2] = byte(r);
            p[3] = 255;
        }
}
} // namespace
static ExtraImageInfo read_xr(Bytes file, Image *image, bool *preview, unsigned edge,
                              const ProfessionalView* view,bool* probe) {
    std::vector<float> scratch;
    auto& rgba=view&&view->linear?*view->linear:scratch;
    auto le = [&](size_t p, unsigned n = 4) {
        expect(p <= file.size() && n <= file.size() - p);
        unsigned value = 0;
        while (n)
            value = value * 256 + file[p + --n];
        return value;
    };
    expect(jxr_signature(file));
    const bool bare=file[0]=='W';
    bool associated=false,linearAssociated=false,integerColour=false;
    HeifColor icc{};
    size_t ifd = bare ? 0 : le(4);
    unsigned count = bare ? 0 : le(ifd, 2);
    expect(bare || (count && count <= 1024));
    unsigned offset = 0, size = 0, width = 0, height = 0, alphaOffset = 0, alphaSize = 0, orientation = 0;
    for (unsigned i = 0; i < count; ++i) {
        size_t p = ifd + 2 + i * 12;
        unsigned tag = le(p, 2);
        if(tag==0xbc01&&le(p+2,2)==1&&le(p+4)==16){
            const size_t start=le(p+8);
            constexpr unsigned char wic[]{0x24,0xc3,0xdd,0x6f,3,0x4e,0xfe,0x4b,0xb1,0x85,0x3d,0x77,0x76,0x8d,0xc9};
            auto type=le(start+15,1);
            if(!std::memcmp(file.data()+start,wic,15)){
                linearAssociated=type==0x1a;
                associated=type==0x10||type==0x17||linearAssociated;
            }
        }
        if(tag==0x8773&&le(p+2,2)==7&&icc.profile.size==0){
            const size_t n=le(p+4),at=le(p+8);
            if(n>=132&&n<=4u*1024*1024&&at<=file.size()&&n<=file.size()-at)
                icc.profile={at,n};
        }
        const unsigned type=le(p+2,2);
        if (tag == 0xbc02) {
            expect((type==3||type==4)&&le(p+4)==1);
            orientation=le(p+8,type==3?2:4);
            expect(orientation<8);
        }
        if (tag != 0xbc80 && tag != 0xbc81 && (tag < 0xbcc0 || tag > 0xbcc3))
            continue;
        unsigned &field = tag == 0xbc80   ? width
                          : tag == 0xbc81 ? height
                          : tag == 0xbcc0 ? offset
                          : tag == 0xbcc1 ? size
                          : tag == 0xbcc2 ? alphaOffset
                                          : alphaSize;
        const bool shortDimension=type==3&&(tag==0xbc80||tag==0xbc81);
        expect(!field&&(type==4||shortDimension)&&le(p+4)==1);
        field=le(p+8,shortDimension?2:4);
        expect(field != 0);
    }
    if (bare) {
        // Standalone JPEG XR codestream. The image header carries the
        // coded extent, orientation and interleaved alpha flag itself.
        expect(file.size()<=0xffffffffu);
        size=unsigned(file.size());
        Bits dimensions{file,96};
        const unsigned n=file[10]&128?16:32;
        width=dimensions.get(n)+1;
        height=dimensions.get(n)+1;
    }
    // A short, frequency-ordered XR file can still contain complete
    // coarse bands. Require an explicit directory extent and packet index.
    const bool clipped=offset<=file.size()&&size>file.size()-offset;
    const unsigned declared=size;
    if(clipped){
        expect(preview&&!alphaOffset&&!alphaSize&&!view&&!probe&&!bare);
        size=unsigned(file.size()-offset);
    }
    expect(offset <= file.size() && size <= file.size() - offset && size >= 20 && width && height && width <= 65536 &&
           height <= 65536 && std::uint64_t(width) * height <= 64 * 1024 * 1024);
    expect(bool(alphaOffset) == bool(alphaSize));
    if (alphaOffset) {
        // Some encoders put the absolute end position in ALPHA_BYTE_COUNT.
        if (alphaSize == file.size())
            alphaSize -= std::min(alphaSize, alphaOffset);
        expect(alphaOffset >= offset + size && alphaOffset <= file.size() && alphaSize >= 20 &&
               alphaSize <= file.size() - alphaOffset);
    }
    if(probe){
        unsigned kind=file[offset+11]&15;
        *probe=!std::memcmp(file.data()+offset,"WMPHOTO\0",8)&&
            (kind==3||kind==4||kind==6||kind==7)&&std::uint64_t(width)*height<=50ull*1024*1024;
        return {"JXR",width,height};
    }
    // PRGBAFloat must be divided by its linear alpha before clamping,
    // sRGB encoding and byte rounding, including in the ordinary SDR viewer.
    ProfessionalView straight{};
    if(image&&!view&&linearAssociated&&(file[offset+11]&15)==7&&
       std::uint64_t(width)*height<=50ull*1024*1024)
        view=&straight;
    auto decode_plane = [&](Bytes stream, bool alpha) {
        const auto size = stream.size();
        expect(!std::memcmp(stream.data(), "WMPHOTO\0", 8));
        Bits bits{stream, 64};
        unsigned reserved = bits.get(8);
        expect((reserved & 0xf7) == 0x11);
        auto options = bits.get(8), word = bits.get(8), fmt = bits.get(8);
        const bool cmyk=(fmt>>4)==4||(fmt>>4)==5;
        expect((options & 3) != 3 && !(word & 0xa) && ((fmt & 0xf0) == 0x70 || cmyk || !(fmt & 0xf0)));
        const unsigned kind=fmt&15;
        if(!alpha&&icc.profile.size&&kind<=2){
            const bool gray=gray_icc(file.subspan(icc.profile.offset,icc.profile.size));
            integerColour=gray?(fmt>>4)==0:(fmt>>4)==7;
        }
        expect(kind>=1 && kind<=7 && kind!=5);
        OutputEncoding encoding[2]{};
        for(auto &e:encoding)e.kind=kind;
        if(cmyk){
            expect(kind<=2);encoding[0].ink=fmt>>4;
            if(image&&icc.profile.size)encoding[0].profile=read_cmyk_icc(file.subspan(icc.profile.offset,icc.profile.size));
        }
        const bool interleaved = word & 1;
        expect(!interleaved || (!alpha && !alphaOffset));
        expect(!alpha || fmt < 16);
        const unsigned depth=kind==1?8:kind>=6?32:16;
        if (!orientation && !alpha)
            orientation = (options >> 3) & 7;
        unsigned length = word & 128 ? 16 : 32;
        expect(bits.get(length) == width - 1 && bits.get(length) == height - 1);
        unsigned nx = 1, ny = 1;
        if (options & 128) {
            nx += bits.get(12);
            ny += bits.get(12);
            expect(nx * ny <= 4096 && (options & 4));
        }
        auto starts = [&](unsigned count) {
            std::vector<unsigned> v{0};
            for (unsigned j = 1; j < count; ++j) {
                unsigned n = bits.get(length / 2);
                expect(n && n <= 4096);
                v.push_back(v.back() + n);
            }
            return v;
        };
        auto xs = starts(nx), ys = starts(ny);
        unsigned leftMargin = 0, topMargin = 0, extendedW = width, extendedH = height;
        if (word & 32) {
            topMargin = bits.get(6);
            leftMargin = bits.get(6);
            extendedH += topMargin + bits.get(6);
            extendedW += leftMargin + bits.get(6);
            expect(!(extendedW % 16 || extendedH % 16));
        }
        expect(xs.back() < (extendedW + 15) / 16 && ys.back() < (extendedH + 15) / 16);
        xs.push_back((extendedW + 15) / 16);
        ys.push_back((extendedH + 15) / 16);
        // Only the indexed representation permits skipping fine detail.
        unsigned filter = options & 3;
        unsigned ratio = edge && ((options & 0x44) == 0x44) ? std::max(width, height) / edge : 0;
        unsigned step = ratio >= 16 ? 16 : ratio >= 4 ? 4 : 1;
        if (leftMargin % step || topMargin % step)
            step = 1;
        bool reduced = step == 16;
        if (preview)
            *preview = step != 1;
        // T.832 8.2. Interleaved planes share packet cursors but have their
        // own quantizers, predictors, entropy models and overlap rows.
        struct Quantization {
            std::array<Components,16> table{};
            unsigned count{};
            bool inherit{};
            unsigned select(Bits& input)const{
                if(count<=1||!input.bit())return 0;
                unsigned k=1+input.get(std::max(1u,unsigned(std::bit_width(count-2))));
                expect(k<count);return k;
            }
        };
        struct Parameters {
            bool rgb{}, scaled{};
            unsigned shift{},bands{};
            Quantization dc,lp,hp;
        };
        auto quantizers=[](Bits& input,Quantization& q,unsigned channels,unsigned count){
            q.count=count;
            for(unsigned i=0;i<count;++i){
                unsigned mode=channels>1?input.get(2):0;
                expect(mode<=2);
                int prev=0;
                for(unsigned c=0;c<channels;++c){
                    if(!c||mode==2||(mode==1&&c==1))prev=input.get(8);
                    q.table[i][c]=prev;
                }
            }
        };
        auto dequant=[](Quantization& q,bool scaled,bool hp){
            for(unsigned i=0;i<q.count;++i)for(unsigned c=0;c<4;++c)
                q.table[i][c]=multiplier(q.table[i][c],scaled,hp||!c);
        };
        unsigned sampling=0;
        Parameters params[2]{};
        const unsigned planes = interleaved ? 2 : 1;
        for (unsigned plane = 0; plane < planes; ++plane) {

            auto &[rgb, scaled, shift, bands, scale, lowScale, highScale] = params[plane];
            rgb = !plane && fmt >= 0x70;
            unsigned internal = bits.get(3);
            bool ink=cmyk&&!plane;
            expect(ink ? internal==4 : rgb ? (internal >= 1 && internal <= 3) : !internal);
            if (rgb && internal != 3)
                sampling = internal;
            scaled = bits.bit();
            bands = bits.get(4);
            expect(bands <= 3);
            auto &enc=encoding[plane];
            if(rgb) {
                auto center=[](unsigned v){
                    expect(v<=4 || v==7);
                    return v==7?0u:v;
                };
                enc.centerX=center(bits.get(4));
                enc.centerY=center(bits.get(4));
                expect((sampling || !enc.centerX) && (sampling==1 || !enc.centerY));
            }
            if(kind==2 || kind==3 || kind==6){shift=bits.get(8);expect(shift<depth);}
            if(kind==7){enc.mantissa=bits.get(8);enc.bias=bits.get(8);expect(enc.mantissa<=23);}
            unsigned channels=ink?4:rgb?3:1;
            if(bits.bit())quantizers(bits,scale,channels,1);
            if(bands<3){
                bits.bit(); // RESERVED_I_BIT
                if(bits.bit())quantizers(bits,lowScale,channels,1);
            }
            if(bands<2){
                bits.bit(); // RESERVED_J_BIT
                if(bits.bit())quantizers(bits,highScale,channels,1);
            }
            bits.align();
        }
        const unsigned bands = interleaved ? std::min(params[0].bands,params[1].bands) : params[0].bands;
        const unsigned packetCount = (options & 64) ? 4 - bands : 1;
        std::vector<unsigned> index(nx * ny * packetCount);
        if (options & 4) {
            expect(bits.get(16) == 1);
            for (auto &pos : index) {
                pos = bits.offset();
                expect(pos <= (clipped?declared:size));
            }
            expect(!index.front());
        }
        auto profile = bits.offset();
        expect(bits.pos / 8 <= size && profile <= size - bits.pos / 8);
        bits.pos += 8 * size_t(profile);
        bool frequency = options & 64;
        const auto packets = stream.subspan(bits.pos / 8);
        if(clipped){
            expect(nx==1&&ny==1&&frequency&&(options&4)&&packetCount>=2&&
                   index[1]>=4&&index[1]<=packets.size()&&!leftMargin&&!topMargin);
            // Use only packets delimited on both sides. The incomplete
            // high-frequency packet is never handed to the bit reader.
            step=packetCount>=3&&index[2]>=index[1]+4&&index[2]<=packets.size()?4:16;
            reduced=step==16;
            *preview=true;
        }
        unsigned w = (width + step - 1) / step, h = (height + step - 1) / step;
        if (image && !alpha)
            *image = {w, h, std::vector<std::uint8_t>(std::size_t(w) * h * 4)};
        if (image && alpha)
            expect(image->width == w && image->height == h);
        if(view){
            expect((alpha||kind>2)&&std::uint64_t(w)*h<=50ull*1024*1024);
            if(!alpha)rgba.resize(image->pixels.size());
            for(auto &e:encoding)e.rgba=rgba.data();
        }
        // Entropy and prediction restart per tile. For soft boundaries
        // only, the two inverse overlap filters span tile edges. Interleave
        // packet readers by row so the filter still needs at most 3 rows.
        const unsigned stages = reduced ? 0 : filter;

        const unsigned delay = std::max(stages, unsigned(sampling == 1 && !reduced));
        const unsigned ring=delay+1+unsigned(encoding[0].centerY && !reduced);
        const bool shared = stages && !(reserved & 8);
        struct Plane {
            std::vector<Components> top;
            Model luma, chroma;
            Lowpass lp;
            Highpass hp;
            std::vector<Macro> north;
            Components prev{}, left{};
            Macro west{};
            Parameters coding;
            unsigned westQP{};
            std::vector<unsigned> northQP;
        };
        struct Packet {
            Bits dc{}, low{}, high{}, flex{};
            int trim{};
            Plane state[2]{};
        };
        for (unsigned start = 0; start < ny; start += shared ? ny : 1)
            for (unsigned first = 0; first < nx; first += shared ? nx : 1) {
                unsigned last = shared ? nx : first + 1;
                unsigned end = shared ? ny : start + 1;
                unsigned cols = xs[last] - xs[first], rows = ys[end] - ys[start];
                std::vector<Tile> buffer[2];
                if (image)
                    for (unsigned p = 0; p < planes; ++p)
                        buffer[p].resize(cols * ring);
                auto lineAt = [&](unsigned p, unsigned i) -> Tile * {
                    return i < rows ? buffer[p].data() + cols * (i % ring) : nullptr;
                };
                for (unsigned ty = start; ty < end; ++ty) {
                    std::vector<Packet> tileRow(last - first);
                    for (unsigned tx = first; tx < last; ++tx) {
                        auto offsets = index.data() + (ty * nx + tx) * packetCount;
                        auto &[bits, low, high, flex, trim, state] = tileRow[tx - first];
                        trim = bands ? 15 : 0;
                        if (frequency && bands < 3) {
                            expect((options & 4) && !packets.empty());
                            Bits *cursors[]{&bits, &low, &high, &flex};
                            for (unsigned j = 0; j < 4 - bands; ++j) {
                                if (j == 3 && !offsets[j])
                                    break;
                                size_t end = j + 1 < packetCount && offsets[j + 1] > offsets[j] ? offsets[j + 1]
                                                                                                : packets.size();
                                expect(end <= packets.size() && end >= offsets[j] + size_t(4));
                                auto &reader = *cursors[j];
                                reader = Bits{packets.subspan(offsets[j], end - offsets[j])};
                                expect(reader.get(24) == 1);
                                reader.get(8);
                                if (reduced || (step == 4 && j == 1))
                                    break;
                                if (j == 3 && (word & 16))
                                    trim = reader.get(4);
                            }
                        } else {
                            expect(offsets[0] < packets.size());
                            bits = Bits{packets.subspan(offsets[0])};
                            expect(bits.get(24) == 1);
                            bits.get(8);
                            if (!frequency && (word & 16))
                                trim = bits.get(4);
                        }
                        // Tile headers precede coefficient data. With frequency
                        // ordering, reduced thumbnails never enter omitted bands.
                        for(unsigned k=0;k<planes;++k){
                            auto& c=state[k].coding;
                            c=params[k];
                            unsigned count=cmyk&&!k?4:c.rgb?3:1;
                            if(!c.dc.count)quantizers(bits,c.dc,count,1);
                            if(c.bands<3&&!reduced&&!c.lp.count){
                                Bits& stream=frequency?low:bits;
                                if(stream.bit())c.lp=c.dc;
                                else quantizers(stream,c.lp,count,1+stream.get(4));
                            }
                            if(c.bands<2&&step==1&&!c.hp.count){
                                Bits& stream=frequency?high:bits;
                                if(stream.bit()){c.hp=c.lp;c.hp.inherit=true;}
                                else quantizers(stream,c.hp,count,1+stream.get(4));
                            }
                            dequant(c.dc,c.scaled,false);dequant(c.lp,c.scaled,false);dequant(c.hp,c.scaled,true);
                        }
                        if (image)
                            for (unsigned k = 0; k < planes; ++k) {
                                if(state[k].coding.lp.count>1)state[k].northQP.resize(xs[tx+1]-xs[tx]);
                                state[k].top.resize(xs[tx + 1] - xs[tx]);
                                if(!reduced)state[k].north.resize(xs[tx + 1] - xs[tx]);
                            }
                    }
                    if (!image)
                        continue;
                    const unsigned stop = ys[ty + 1] - ys[start] + (ty + 1 == end ? delay : 0);
                    for (unsigned r = ys[ty] - ys[start]; r < stop; ++r) {
                        unsigned y = (r + ys[start] - ys[ty]) * 16;
                        for (unsigned tx = first; r < rows && tx < last; ++tx) {
                            auto &[bits, low, high, flex, trim, state] = tileRow[tx - first];
                            for (unsigned x = 0; x < xs[tx + 1] - xs[tx]; ++x) {
                                for (unsigned plane = 0; plane < planes; ++plane) {
                                    auto &[top, luma, chroma, lp, hp, north, prev, left, west, coding, westQP, northQP] = state[plane];
                                    auto &[rgb, scaled, shift, planeBands, dcQ, lowQ, highQ] = coding;
                                    auto& scale=dcQ.table[0];
                                    unsigned li=reduced?0:lowQ.select(frequency?low:bits);
                                    unsigned hi=step!=1?0:highQ.inherit?li:highQ.select(frequency?high:bits);
                                    auto& lowScale=lowQ.table[li];
                                    auto& highScale=highQ.table[hi];
                                    if (!x) {
                                        prev = {};
                                        left = {};
                                        west = {};
                                    }
                                    auto line = lineAt(plane, r) + (xs[tx] - xs[first]);
                                    bool ink=cmyk&&!plane;
                                    const int channels=ink?4:rgb?3:1;
                                    unsigned sub = rgb ? sampling : 0;
                                    int code = rgb ? flags(bits) : 4 * int(bits.bit());
                                    Components current{luma.decode(bits, code & 4), 0, 0};
                                    if (rgb) {
                                        current[1] = chroma.decode(bits, code & 2);
                                        current[2] = chroma.decode(bits, code & 1);
                                    }
                                    int activity=120*(bool(code&2)+bool(code&1));
                                    if(ink){
                                        // All four DC magnitudes share the luma VLC.
                                        std::swap(luma.bits,chroma.bits);
                                        for(int c=1;c<4;++c){
                                            bool large=bits.bit();
                                            current[c]=luma.decode(bits,large);
                                            activity+=80*int(large);
                                        }
                                        std::swap(luma.bits,chroma.bits);
                                    }
                                    bool adapt = x % 16 == 0 || x + 1 == top.size();
                                    luma.update(240 * bool(code & 4), adapt);
                                    chroma.update(activity, adapt);
                                    auto strength = [&](Components a) {
                                        return (sub == 1   ? 8
                                                : sub == 2 ? 4
                                                           : 2) *
                                                   std::abs(a[0] - prev[0]) +
                                               std::abs(a[1] - prev[1]) + std::abs(a[2] - prev[2]);
                                    };
                                    int h = strength(left), v = strength(top[x]);
                                    Components pixels{};
                                    for (int i = 0; i < channels; ++i) {
                                        int a = left[i], b = top[x][i];
                                        current[i] += !y          ? a
                                                      : !x        ? b
                                                      : h * 4 < v ? b
                                                      : v * 4 < h ? a
                                                                  : (a + b + (i && sub)) >> 1;
                                        auto value = std::int64_t(current[i]) * scale[i];
                                        expect(std::abs(value) < (1 << 20));
                                        pixels[i] = int(value);
                                    }
                                    prev = top[x];
                                    top[x] = left = current;
                                    Macro coeff{};
                                    if (!reduced && planeBands < 3) {
                                        coeff = lp.read((options & 64) ? low : bits, rgb, ink, x, adapt, sub);
                                        bool useWest = x && westQP==li && (!y || v * 4 < h);
                                        bool useNorth = y && (northQP.empty()||northQP[x]==li) && (!x || h * 4 < v);
                                        if (sub)
                                            for (unsigned k = 1; k < 3; ++k) {
                                                auto &p = coeff[k];
                                                if (useWest)
                                                    p[2] += west[k][2];
                                                if (useNorth)
                                                    p[1] += north[x][k][sub == 1 ? 1 : 5];
                                                if (sub == 2) {
                                                    if (useWest) {
                                                        p[4] += west[k][4];
                                                        p[6] += west[k][6];
                                                    }
                                                    if (useNorth) {
                                                        p[4] += north[x][k][4];
                                                        p[5] += p[1];
                                                    }
                                                }
                                            }
                                        for (unsigned k = 0; k < (sub ? 1u : unsigned(channels)); ++k)
                                            for (unsigned i = 1; i <= 3; ++i) {
                                                if (useWest)
                                                    coeff[k][4 * i] += west[k][4 * i];
                                                if (useNorth)
                                                    coeff[k][i] += north[x][k][i];
                                            }
                                        for (int k=0;k<channels;++k)
                                            for (int p : coeff[k])
                                                expect(std::abs(p) < (1 << 20));
                                        north[x] = west = coeff;
                                        if(!northQP.empty())northQP[x]=westQP=li;
                                    }
                                    Tile &tile = line[x];
                                    // The first pass over the ring is already zeroed.
                                    // Lower-resolution passes have no highpass coefficients.
                                    if(r>=ring)std::fill_n(tile.begin(),channels,Tile::value_type{});
                                    if (step == 1 && planeBands < 2)
                                        hp.read(tile, frequency ? high : bits, frequency ? flex : bits, planeBands?15:trim, rgb, ink, x, y,
                                                adapt, coeff, highScale, sub);
                                    for (int k = 0; k < channels; ++k) {
                                        coeff[k][0] = pixels[k];
                                        if(lowScale[k]!=1)for (int j = 1; j < 16; ++j) {
                                            auto q = std::int64_t(coeff[k][j]) * lowScale[k];
                                            expect(std::abs(q) < (1 << 20));
                                            coeff[k][j] = int(q);
                                        }
                                        if (k && sub)
                                            chromaTransform(coeff[k], sub);
                                        else
                                            transform(coeff[k]);
                                        for (int j = 0; j < (reduced ? 1 : 16); ++j) {
                                            tile[k][j][0] = coeff[k][j] * (scaled && k ? 2 : 1);
                                        }
                                    }
                                }
                            }
                        }
                        for (unsigned plane = 0; plane < planes; ++plane) {
                            auto row = [&](unsigned i) { return lineAt(plane, i); };
                            bool ink=cmyk&&!plane;
                            auto rgb = params[plane].rgb;
                            auto scaled = params[plane].scaled;
                            unsigned i = r;
                            if (stages == 2) {
                                if (i <= rows) {
                                    overlap<4>(row(i - 1), row(i), cols, ink ? 4 : rgb && !sampling ? 3 : 1);
                                    if (rgb && sampling)
                                        chromaOverlap(row(i - 1), row(i), cols, sampling);
                                }
                                if (!i)
                                    continue;
                                --i;
                            }
                            if (auto ready = row(i)) {
                                for (unsigned x = 0; x < cols; ++x)
                                    for (int k = 0; k < (ink ? 4 : rgb ? 3 : 1); ++k)
                                    {
                                        int count=reduced?1:k&&sampling?4*int(sampling):16;
                                        auto channel=ready[x][k].data();
                                        for(int j=0;j<count;j++)expect(channel[j][0]>-(1<<23)&&channel[j][0]<(1<<23));
                                        if(step!=1&&!stages&&!sampling){
                                            for(int j=0;j<count;j++){
                                                int half=channel[j][0]>>1;
                                                channel[j][0]=half-(half>>1);
                                            }
                                        }else if(count==1)transform(*channel);
                                        else for(int j=0;j<count;j+=4)transformFour(channel+j);
                                        if(stages)for(int j=0;j<count;j++)
                                            for(int p:channel[j])expect(std::abs(p)<(1<<22));
                                    }
                            }
                            unsigned sub = rgb ? sampling : 0;
                            if (delay) {
                                if (stages) {
                                    overlap<16>(row(i - 1), row(i), cols, ink ? 4 : rgb && !sub ? 3 : 1);
                                    if (sub == 1)
                                        overlap<8>(row(i - 1), row(i), cols, 3, 1);
                                    if (sub == 2)
                                        overlap<8, 16>(row(i - 1), row(i), cols, 3, 1);
                                }
                                if (!i)
                                    continue;
                                --i;
                            }
                            const bool fast = !ink && !sub && depth == 8 && !params[plane].shift &&
                                              step == 1 && !alpha && !plane;
                            auto write = fast ? block<true> : block<false>;
                            for (unsigned x = 0; x < cols; ++x)
                                write(*image, (xs[first] + x) * 16 / step, (ys[start] + i) * 16 / step, row(i)[x],
                                      scaled, step, alpha || plane, leftMargin / step, topMargin / step, depth,
                                      params[plane].shift, sub,
                                      sub == 1 && i + 1 < rows && !reduced ? row(i + 1) + x : nullptr, x + 1 < cols,
                                      encoding[plane], i && encoding[plane].centerY && !reduced ? row(i-1)+x : nullptr,
                                      x!=0);
                        }
                    }
                }
            }
    };
    decode_plane(file.subspan(offset, size), false);
    if (alphaOffset)
        decode_plane(file.subspan(alphaOffset, alphaSize), true);
    if(view){
        // Work in source linear light until unassociation, orientation
        // and exposure are complete. Reuse the caller's float surface.
        // Indexed reduced planes use the actual decoded dimensions.
        width=image->width;height=image->height;
        Image oriented;
        if(orientation)oriented={orientation&4?height:width,orientation&4?width:height,
                                std::vector<std::uint8_t>(image->pixels.size())};
        auto& target=orientation?oriented:*image;
        std::vector<float> source;
        if(orientation&&view->linear)source.swap(rgba);
        const auto& samples=source.empty()?rgba:source;
        pro::Display display(target,*view);
        for(unsigned y=0;y<height;++y)for(unsigned x=0;x<width;++x){
            unsigned u=orientation&4?height-1-y:x,v=orientation&4?x:y;
            if(orientation&2)u=target.width-1-u;
            if(orientation&1)v=target.height-1-v;
            auto q=samples.data()+4*(y*width+x);
            float factor=associated?(q[3]>0?1/q[3]:0):1;
            display.store(target.pixels.data()+4*(v*target.width+u),q[0]*factor,q[1]*factor,q[2]*factor,q[3]);
        }
        if(orientation)*image=std::move(oriented);
        return {"JXR",image->width,image->height};
    }
    if(associated&&image){
        for(size_t i=0;i<image->pixels.size();i+=4){
            auto p=image->pixels.data()+i;
            unsigned a=p[3];
            if(a==255)continue;
            for(int c=0;c<3;++c){
                if(!a){p[c]=0;continue;}
                if(!linearAssociated){p[c]=uint8_t(std::min(255u,(p[c]*255+a/2)/a));continue;}
                // PRGBAFloat premultiplies in linear light, before the SDR transfer.
                double s=p[c]/255.;
                double v=s<=.04045?s/12.92:std::pow((s+.055)/1.055,2.4);
                v=std::min(1.,v*255/a);
                p[c]=uint8_t(255*(v<=.0031308?12.92*v:1.055*std::pow(v,1/2.4)-.055)+.5);
            }
        }
    }
    if(image&&integerColour&&icc.profile.size){
        try{heif_icc_to_srgb(*image,file,&icc,2);}
        catch(const HeifUnsupported&){ /* preserve RGB for non-matrix profiles */ }
    }
    if (orientation && image) {
        const unsigned w = image->width, h = image->height;
        const bool rotate = orientation & 4;
        Image dst{rotate ? h : w, rotate ? w : h, std::vector<std::uint8_t>(image->pixels.size())};
        for (unsigned y = 0; y < h; ++y)
            for (unsigned x = 0; x < w; ++x) {
                unsigned u = rotate ? h - 1 - y : x, v = rotate ? x : y;
                if (orientation & 2)
                    u = dst.width - 1 - u;
                if (orientation & 1)
                    v = dst.height - 1 - v;
                std::copy_n(image->pixels.data() + 4 * (y * w + x), 4, dst.pixels.data() + 4 * (v * dst.width + u));
            }
        *image = std::move(dst);
    }
    if (orientation & 4)
        std::swap(width, height);
    return {"JXR", width, height};
}
ExtraImageInfo read_jxr(Bytes file,Image* image,bool* preview,unsigned edge){
    return read_xr(file,image,preview,edge,nullptr,nullptr);
}
bool jxr_hdr(Bytes file) noexcept{
    bool linear=false;
    try{read_xr(file,nullptr,nullptr,0,nullptr,&linear);}catch(...){return false;}
    return linear;
}
Image decode_jxr_hdr(Bytes file,const ProfessionalView& view){
    Image image;
    expect(!view.layer);
    if(!view.linear&&!view.shoulder&&view.exposure==1)read_jxr(file,&image);
    else read_xr(file,&image,nullptr,0,&view,nullptr);
    return image;
}
} // namespace cpv
