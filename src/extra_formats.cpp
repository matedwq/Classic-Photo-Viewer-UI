#include "read_number.hpp"
#include "cyrillic.hpp"
#include "tiff_fax.hpp"
#include "hevc_color.hpp"
#include "hevc_previous.hpp"
#include "deflate.hpp"
#include "jpeg.hpp"
#include "heif_parallel.hpp"
#include "scene.hpp"
#include "scientific.hpp"
#include "extra_formats.hpp"
#include "lz4_block.hpp"
#include "av1_color.hpp"
#include "av1_obu.hpp"
#include "j2k.hpp"
#include "png.hpp"
#include "svg.hpp"
#include "jxr.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <cmath>
#include <cstring>
#include <limits>
#include <map>
#include <optional>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>

namespace cpv {
namespace {
using B = std::span<const std::uint8_t>;
using P = std::array<std::uint8_t, 4>;
using U = std::uint32_t;
using byte = std::uint8_t;
using S = std::string_view;
void check(bool ok) {
    if (!ok)
        throw std::runtime_error("Invalid or unsupported raster data");
}
B slice(B b, size_t off, size_t size) {
    check(off <= b.size() && size <= b.size() - off);
    return b.subspan(off, size);
}
bool is(B b, S name) { return b.size() >= name.size() && !std::memcmp(b.data(), name.data(), name.size()); }
U le(B b, size_t pos, unsigned n = 4) {
    auto a = slice(b, pos, n);
    U v = 0;
    for (unsigned i = 0; i < n; i++)
        v |= U(a[i]) << (8 * i);
    return v;
}
U be(B b, size_t pos, unsigned n = 4) {
    U v = 0;
    for (auto a : slice(b, pos, n))
        v = v * 256 + a;
    return v;
}
struct Reader {
    B b;
    size_t pos{};
    byte take() {
        check(pos < b.size());
        return b[pos++];
    }
    bool ws() { return pos < b.size() && (b[pos] == 32 || (b[pos] >= 9 && b[pos] <= 13)); }
    S token(bool bit = false) {
        while (true) {
            while (ws())
                ++pos;
            check(pos < b.size());
            if (b[pos] != '#')
                break;
            while (pos < b.size() && b[pos] != 10 && b[pos] != 13)
                ++pos;
        }
        auto start = pos;
        if (bit)
            ++pos;
        else
            while (pos < b.size() && !ws() && b[pos] != '#')
                ++pos;
        check(pos > start && pos - start <= 128);
        return {reinterpret_cast<const char *>(b.data() + start), pos - start};
    }
    U number(bool bit = false) {
        auto s = token(bit);
        U n = 0;
        auto r = ::cpv::read_number(s.data(), s.data() + s.size(), n);
        check(r.ec == std::errc{} && r.ptr == s.data() + s.size());
        return n;
    }
    void separator() {
        check(ws());
        if (take() == 13 && pos < b.size() && b[pos] == 10)
            ++pos;
    }
};
// A compressed KTX2 mip encloses every face and depth slice. Retain
// at most one small inflated level in its owning scene. Never cache a
// borrowed pointer, a shell stream, or pixels shared across files.
struct TextureLevel {
    std::mutex lock;
    U entry=UINT32_MAX;
    std::shared_ptr<const std::vector<byte>> data;
};
struct Output {
    ExtraImageInfo info;
    Image im;
    bool decode;
    unsigned edge;
    const TextureStream *source{};
    std::vector<byte> selected{};
    U mip=UINT32_MAX,face=0;
    TextureLevel* level{};
    U choose(U w,U h,U count)const;
    size_t length(B b) const { return source ? size_t(source->length) : b.size(); }
    B payload(B b, size_t pos, size_t n) {
        if (!source)
            return slice(b, pos, n);
        check(n <= 32u * 1024 * 1024 && pos <= source->length && n <= source->length - pos);
        selected.resize(n);
        source->read(source->context, pos, selected);
        return selected;
    }
    bool init(S name, U w, U h) {
        check(w && h && w <= 65536 && h <= 65536 && std::uint64_t(w) * h <= 64 * 1024 * 1024);
        info = {name, w, h};
        return decode;
    }
    void allocate() {
        im = {info.width, info.height, std::vector<byte>(size_t(info.width) * info.height * 4)};
    }
    void put(size_t i, P pixel) { std::memcpy(im.pixels.data() + 4 * i, pixel.data(), 4); }
};
// Stream opaque rows into the same rational box filter used by the shell.
// Each source pixel overlaps at most two destination columns and rows.
// Retain only one row of weighted sums and the finished thumbnail.
struct OpaqueRows {
    using Sum = std::array<std::uint64_t,3>;
    Output &out;
    std::vector<Sum> sums;
    std::vector<byte> row;
    explicit OpaqueRows(Output &o) : out(o) {}
    void start(bool opaque) {
        auto w=out.info.width, h=out.info.height, edge=out.edge;
        auto n=std::max(w,h);
        if (!opaque || !edge || edge>1024 || n<=edge) {
            out.allocate();
            return;
        }
        auto scale=[&](U k){return std::max(1u,(k*edge+n/2)/n);};
        auto tw=scale(w),th=scale(h);
        out.im={tw,th,std::vector<byte>(size_t(tw)*th*4,255)};
        row.resize(size_t(w)*4);
        sums.resize(tw);
    }
    byte *line(U y) {
        return row.empty()?out.im.pixels.data()+size_t(y)*out.im.width*4:row.data();
    }
    void finish(U y) {
        if (row.empty()) return;
        auto w=out.info.width, h=out.info.height, tw=out.im.width, th=out.im.height;
        for (U top=y*th;top<(y+1)*th;) {
            U j=top/h, end=std::min((j+1)*h,(y+1)*th);
            for (U i=0;i<tw;++i) {
                U left=i*w, right=left+w, a=left/tw, b=(right-1)/tw;
                auto p=row.data()+a*4;
                for (unsigned c=0;c<3;++c) {
                    U v=p[c]*(std::min((a+1)*tw,right)-left);
                    for (U x=a+1;x<b;++x) v+=row[x*4+c]*tw;
                    if (b!=a) v+=row[b*4+c]*(right-b*tw);
                    sums[i][c]+=std::uint64_t(v)*(end-top);
                }
            }
            if (end==(j+1)*h) {
                auto dst=out.im.pixels.data()+size_t(j)*tw*4;
                U area=w*h;
                for (U i=0;i<tw;++i) {
                    for (unsigned c=0;c<3;++c) dst[4*i+c]=byte((sums[i][c]+area/2)/area);
                    sums[i]={};
                }
            }
            top=end;
        }
    }
};

byte scale(unsigned n, unsigned max) {
    check(n <= max);
    return byte((n * 255 + max / 2) / max);
}
void netpbm(B b, Output &o) {
    Reader r{b, 2};
    auto type = b[1];
    bool floating = type == 'F' || type == 'f';
    U w = 0, h = 0, m = 0, c = 1;
    float factor = 1;
    if (type == '7') {
        for (unsigned i = 0;; ++i) {
            check(i < 32);
            auto key = r.token();
            if (key == "ENDHDR")
                break;
            if (key == "WIDTH")
                w = r.number();
            else if (key == "HEIGHT")
                h = r.number();
            else if (key == "DEPTH")
                c = r.number();
            else if (key == "MAXVAL")
                m = r.number();
            else if (key == "TUPLTYPE") {
                auto v = r.token();
                check(v == "RGB" || v == "RGB_ALPHA" || v == "GRAYSCALE" || v == "GRAYSCALE_ALPHA" ||
                      v == "BLACKANDWHITE" || v == "BLACKANDWHITE_ALPHA");
            } else
                check(false);
        }
    } else {
        w = r.number();
        h = r.number();
        if (floating) {
            auto s = r.token();
            auto v = ::cpv::read_number(s.data(), s.data() + s.size(), factor);
            check(v.ec == std::errc{} && v.ptr == s.data() + s.size() && std::isfinite(factor) && factor != 0);
            m = 1;
            c = type == 'F' ? 3 : 1;
        } else {
            m = type == '1' || type == '4' ? 1 : r.number();
            if (type == '3' || type == '6')
                c = 3;
        }
    }
    check(m && m <= 65535 && c && c <= 4);
    if (!o.init(floating                     ? "PFM"
                : type == '7'                ? "PAM"
                : type == '1' || type == '4' ? "PBM"
                : c == 1                     ? "PGM"
                                             : "PPM",
                w, h))
        return;
    const bool ascii = type <= '3';
    if (!ascii) {
        r.separator();
        (void)slice(b, r.pos,
                    type == '4' ? size_t((w + 7) / 8) * h
                                : size_t(w) * h * c *
                                      (floating  ? 4
                                       : m > 255 ? 2
                                                 : 1));
    }
    o.allocate();
    auto sample = [&]() -> byte {
        if (floating) {
            auto v = std::bit_cast<float>(factor < 0 ? le(b, r.pos) : be(b, r.pos));
            r.pos += 4;
            check(std::isfinite(v));
            auto t = std::clamp(double(v) * std::abs(factor), 0., 1.);
            return byte(255 * (t <= .0031308 ? t * 12.92 : 1.055 * std::pow(t, 1. / 2.4) - .055) + .5);
        }
        if (ascii)
            return scale(r.number(type == '1'), m);
        U a = r.take();
        if (m > 255)
            a = a * 256 + r.take();
        return scale(a, m);
    };
    for (U y = 0; y < h; y++) {
        byte bits = 0;
        for (U x = 0; x < w; x++) {
            P p{0, 0, 0, 255};
            if (type == '4') {
                if (!(x % 8))
                    bits = r.take();
                p[0] = p[1] = p[2] = bits & (128 >> (x % 8)) ? 0 : 255;
            } else {
                if (c >= 3) {
                    p[2] = sample();
                    p[1] = sample();
                    p[0] = sample();
                } else
                    p[0] = p[1] = p[2] = type == '1' ? byte(255 - sample()) : sample();
                if (!(c & 1))
                    p[3] = sample();
            }
            o.put(size_t(floating ? h - 1 - y : y) * w + x, p);
        }
    }
}
void pcx(B b, Output &o, bool dcx) {
    if (dcx) {
        auto offset = le(b, 4), end = le(b, 8);
        check(offset >= 4100 && offset < b.size() && (!end || end > offset));
        b = slice(b, offset, (end ? end : b.size()) - offset);
    }
    check(b.size() >= 128 && b[0] == 10 && b[2] <= 1);
    U w = le(b, 8, 2) + 1 - le(b, 4, 2), h = le(b, 10, 2) + 1 - le(b, 6, 2), bits = b[3], planes = b[65],
      stride = le(b, 66, 2);
    check((bits == 1 || bits == 2 || bits == 4 || bits == 8) && planes && planes <= 4 &&
          (bits * planes <= 4 || (bits == 8 && (planes == 1 || planes == 3 || planes == 4))));
    // Some encoders round the row to a multiple of four bytes.
    // If the declared stride cannot fit the visible samples, use the
    // minimum even pitch and still require complete RLE output.
    if (stride < (w * bits + 7) / 8 && w <= 65536)
        stride = ((w * bits + 15) / 16) * 2;
    check(stride >= (w * bits + 7) / 8 && std::uint64_t(stride) * planes * h <= 256 * 1024 * 1024);
    if (!o.init(dcx ? "DCX" : "PCX", w, h))
        return;
    B pal = b.subspan(16, 48);
    if (bits == 8 && planes == 1) {
        pal = {};
        if (b.size() >= 897 && b[b.size() - 769] == 12) {
            pal = b.last(768);
            b = b.first(b.size() - 769);
        }
    }
    if (bits == 1 && planes == 1 && std::equal(pal.begin(), pal.begin() + 3, pal.begin() + 3))
        pal = {};
    o.allocate();
    Reader r{b, 128};
    std::vector<byte> line(stride * planes);
    unsigned run = 0;
    byte value = 0;
    for (U y = 0; y < h; y++) {
        for (auto &a : line) {
            if (!run) {
                value = r.take();
                run = 1;
                if (b[2] && value >= 192) {
                    run = value & 63;
                    check(run != 0);
                    value = r.take();
                }
            }
            a = value;
            --run;
        }
        for (U x = 0; x < w; x++) {
            P p{0, 0, 0, 255};
            if (bits == 8 && planes >= 3) {
                p = {line[x + 2 * stride], line[x + stride], line[x],
                     byte(planes == 4 ? line[x + 3 * stride] : 255)};
            } else {
                U index = 0;
                for (U j = 0; j < planes; j++)
                    index |= ((line[j * stride + x * bits / 8] >> (8 - bits - x * bits % 8)) & ((1u << bits) - 1))
                             << (bits * j);
                if (pal.empty())
                    p[0] = p[1] = p[2] = scale(index, (1u << bits) - 1);
                else
                    for (U j = 0; j < 3; j++)
                        p[2 - j] = pal[3 * index + j];
            }
            o.put(size_t(y) * w + x, p);
        }
    }
    check(!run);
}
void qoi(B b, Output &o) {
    check(b.size() >= 22 && (b[12] == 3 || b[12] == 4) && b[13] <= 1);
    U w = be(b, 4), h = be(b, 8);
    if (!o.init("QOI", w, h))
        return;
    check(be(b, b.size() - 8) == 0 && be(b, b.size() - 4) == 1);
    o.allocate();
    Reader r{b.first(b.size() - 8), 14};
    P p{0, 0, 0, 255};
    std::array<P, 64> hash{};
    for (size_t i = 0; i < size_t(w) * h;) {
        unsigned a = r.take(), count = 1;
        if (a >= 254) {
            p[2] = r.take();
            p[1] = r.take();
            p[0] = r.take();
            if (a == 255)
                p[3] = r.take();
        } else if (a >= 192)
            count = a - 191;
        else if (a >= 128) {
            int dg = int(a) - 160, v = r.take();
            p[2] = byte(p[2] + dg + (v >> 4) - 8);
            p[1] = byte(p[1] + dg);
            p[0] = byte(p[0] + dg + (v & 15) - 8);
        } else if (a >= 64) {
            for (U j = 0; j < 3; ++j)
                p[j] = byte(p[j] + ((a >> (2 * j)) & 3) - 2);
        } else
            p = hash[a];
        hash[(3 * p[2] + 5 * p[1] + 7 * p[0] + 11 * p[3]) % 64] = p;
        check(count <= size_t(w) * h - i);
        while (count--)
            o.put(i++, p);
    }
    check(r.pos == r.b.size());
}
void icon(B b, Output &o) {
    U n = le(b, 4, 2);
    check(n && n <= 1024);
    (void)slice(b, 6, 16 * n);
    U score = 0, w = 0, h = 0;
    B data;
    for (U i = 0; i < n; i++) {
        auto e = b.subspan(6 + i * 16, 16);
        auto size = le(e, 8), off = le(e, 12);
        // Old single-cursor writers count just the XOR plane. DIB and
        // mask bounds remain mandatory against the sole remaining entry.
        if (b[2] == 2 && n == 1 && off < b.size() && size && size < 40)
            size = U(b.size() - off);
        if (!size || off < 6 + n * 16 || off > b.size() || size > b.size() - off)
            continue;
        U x = e[0] ? e[0] : 256, y = e[1] ? e[1] : 256;
        auto rank = x * y * 256 + (b[2] == 1 ? std::min(64u, le(e, 6, 2)) : 0);
        if (rank > score) {
            w = x;
            h = y;
            score = rank;
            data = b.subspan(off, size);
        }
    }
    if (!o.init(b[2] == 1 ? "ICO" : "CUR", w, h))
        return;
    if (has_png_signature(data)) {
        check(be(data, 16) == w && be(data, 20) == h && png_display_height(data) == h);
        o.im = decode_png(data);
        return;
    }
    U header = le(data, 0), bits = le(data, 14, 2);
    check(header >= 40 && header <= 124 && le(data, 4) == w && le(data, 8) == 2 * h && le(data, 12, 2) == 1 &&
          !le(data, 16));
    check(bits == 1 || bits == 4 || bits == 8 || bits == 24 || bits == 32);
    U colors = le(data, 32);
    if (!colors && bits <= 8)
        colors = 1u << bits;
    check(colors <= 256);
    U stride = ((w * bits + 31) / 32) * 4, maskStride = ((w + 31) / 32) * 4;
    auto pal = slice(data, header, colors * 4), pixels = slice(data, header + colors * 4, h * stride);
    auto mask = data.subspan(header + colors * 4 + h * stride);
    o.allocate();
    bool alpha = false;
    for (U y = 0; y < h; ++y)
        for (U x = 0; x < w; ++x) {
            auto row = pixels.subspan((h - 1 - y) * stride, stride);
            P p{0, 0, 0, 255};
            if (bits <= 8) {
                U k = (row[x * bits / 8] >> (8 - bits - x * bits % 8)) & ((1u << bits) - 1);
                check(k < colors);
                std::memcpy(p.data(), pal.data() + 4 * k, 3);
            } else {
                std::memcpy(p.data(), row.data() + x * (bits / 8), bits / 8);
                alpha |= bits == 32 && p[3] != 0;
            }
            o.put(y * w + x, p);
        }
    if (!alpha) {
        check(mask.size() >= maskStride * h || bits == 32);
        for (U y = 0; y < h; ++y)
            for (U x = 0; x < w; ++x)
                o.im.pixels[(y * w + x) * 4 + 3] =
                    mask.size() >= maskStride * h && (mask[(h - 1 - y) * maskStride + x / 8] & (128 >> (x % 8)))
                        ? 0
                        : 255;
    }
}
void icns(B b, Output &o) {
    check(be(b, 4) == b.size());
    b = b.subspan(8);
    B best;
    U width = 0, count = 0;
    while (!b.empty()) {
        auto n = be(b, 4);
        check(n >= 8 && n <= b.size() && ++count <= 1024);
        auto payload = b.subspan(8, n - 8);
        b = b.subspan(n);
        U w = 0, h = 0;
        if (has_png_signature(payload)) {
            w = be(payload, 16);
            h = be(payload, 20);
        } else if (has_j2k_signature(payload)) {
            auto size = j2k_size(payload);
            w = size.first;
            h = size.second;
        }
        if (w == h && w <= 1024 && w > width) {
            width = w;
            best = payload;
        }
    }
    if (o.init("ICNS", width, width)) {
        if (has_png_signature(best)) {
            check(png_display_height(best) == width);
            o.im = decode_png(best);
        } else
            o.im = decode_j2k(best, o.edge);
    }
}
P rgb565(U v) {
    U b = v & 31, g = (v >> 5) & 63, r = v >> 11;
    return {byte((b << 3) | (b >> 2)), byte((g << 2) | (g >> 4)), byte((r << 3) | (r >> 2)), 255};
}
std::array<byte, 16> bc4(B block, bool snorm = false) {
    auto expand = [&](byte v) { return snorm ? std::max(-127, int(std::bit_cast<std::int8_t>(v))) : int(v); };
    int a = expand(block[0]), z = expand(block[1]), n = a > z ? 7 : 5;
    auto quantize = [&](int v, int divisor) {
        return snorm ? byte(((v + 127 * divisor) * 255 + 127 * divisor) / (254 * divisor)) : byte(v / divisor);
    };
    std::array<byte, 8> t{quantize(a, 1), quantize(z, 1), 0, 0, 0, 0, 0, 255};
    for (int j = 1; j < n; ++j)
        t[j + 1] = quantize((n - j) * a + j * z, n);
    std::array<byte, 16> out;
    for (U i = 0; i < 16; ++i)
        out[i] = t[(le(block, 2 + 3 * i / 8, 3 * i / 8 == 5 ? 1 : 2) >> (3 * i % 8)) & 7];
    return out;
}
static constexpr U subsets2[] = {
    0x50505050u, 0x40404040u, 0x54545454u, 0x54505040u, 0x50404000u, 0x55545450u, 0x55545040u, 0x54504000u,
    0x50400000u, 0x55555450u, 0x55544000u, 0x54400000u, 0x55555440u, 0x55550000u, 0x55555500u, 0x55000000u,
    0x55150100u, 0x00004054u, 0x15010000u, 0x00405054u, 0x00004050u, 0x15050100u, 0x05010000u, 0x40505054u,
    0x00404050u, 0x05010100u, 0x14141414u, 0x05141450u, 0x01155440u, 0x00555500u, 0x15014054u, 0x05414150u,
    0x44444444u, 0x55005500u, 0x11441144u, 0x05055050u, 0x05500550u, 0x11114444u, 0x41144114u, 0x44111144u,
    0x15055054u, 0x01055040u, 0x05041050u, 0x05455150u, 0x14414114u, 0x50050550u, 0x41411414u, 0x00141400u,
    0x00041504u, 0x00105410u, 0x10541000u, 0x04150400u, 0x50410514u, 0x41051450u, 0x05415014u, 0x14054150u,
    0x41050514u, 0x41505014u, 0x40011554u, 0x54150140u, 0x50505500u, 0x00555050u, 0x15151010u, 0x54540404u,
};
static constexpr byte anchorBC[] = {
    15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 2,  8, 2,  2, 8,
    8,  15, 2,  8,  2,  2,  8,  8,  2,  2,  15, 15, 6,  8,  2,  8,  15, 15, 2, 8,  2, 2,
    2,  15, 15, 6,  6,  2,  6,  8,  15, 15, 2,  2,  15, 15, 15, 15, 15, 2,  2, 15,
};
// BC7 per Khronos ARB_texture_compression_bptc, revision 9, tables M,
// P2/P3 and A2/A3. Each 32-bit word packs sixteen 2-bit subset IDs.
std::array<P, 16> bc7(B block) {
    struct Mode {
        U sets, partitionBits, rgb, alpha, index, second;
    };
    static constexpr Mode modes[] = {{3, 4, 4, 0, 3, 0}, {2, 6, 6, 0, 3, 0}, {3, 6, 5, 0, 2, 0},
                                     {2, 6, 7, 0, 2, 0}, {1, 0, 5, 6, 2, 3}, {1, 0, 7, 8, 2, 2},
                                     {1, 0, 7, 7, 4, 0}, {2, 6, 5, 5, 2, 0}};

    static constexpr U three[] = {
        0xaa685050u, 0x6a5a5040u, 0x5a5a4200u, 0x5450a0a8u, 0xa5a50000u, 0xa0a05050u, 0x5555a0a0u, 0x5a5a5050u,
        0xaa550000u, 0xaa555500u, 0xaaaa5500u, 0x90909090u, 0x94949494u, 0xa4a4a4a4u, 0xa9a59450u, 0x2a0a4250u,
        0xa5945040u, 0x0a425054u, 0xa5a5a500u, 0x55a0a0a0u, 0xa8a85454u, 0x6a6a4040u, 0xa4a45000u, 0x1a1a0500u,
        0x0050a4a4u, 0xaaa59090u, 0x14696914u, 0x69691400u, 0xa08585a0u, 0xaa821414u, 0x50a4a450u, 0x6a5a0200u,
        0xa9a58000u, 0x5090a0a8u, 0xa8a09050u, 0x24242424u, 0x00aa5500u, 0x24924924u, 0x24499224u, 0x50a50a50u,
        0x500aa550u, 0xaaaa4444u, 0x66660000u, 0xa5a0a5a0u, 0x50a050a0u, 0x69286928u, 0x44aaaa44u, 0x66666600u,
        0xaa444444u, 0x54a854a8u, 0x95809580u, 0x96969600u, 0xa85454a8u, 0x80959580u, 0xaa141414u, 0x96960000u,
        0xaaaa1414u, 0xa05050a0u, 0xa0a5a5a0u, 0x96000000u, 0x40804080u, 0xa9a8a9a8u, 0xaaaaaa44u, 0x2a4a5254u,
    };

    static constexpr byte anchor3a[] = {
        3,  3,  15, 15, 8, 3,  15, 15, 8,  8,  6, 6,  6, 5,  3, 3,  3,  3,  8,  15, 3,  3,
        6,  10, 5,  8,  8, 6,  8,  5,  15, 15, 8, 15, 3, 5,  6, 10, 8,  15, 15, 3,  15, 5,
        15, 15, 15, 15, 3, 15, 5,  5,  5,  8,  5, 10, 5, 10, 8, 13, 15, 12, 3,  3,
    };
    static constexpr byte anchor3b[] = {
        15, 8, 8, 3,  15, 15, 3,  8,  15, 15, 15, 15, 15, 15, 15, 8,  15, 8,  15, 3,  15, 8,
        15, 8, 3, 15, 6,  10, 15, 15, 10, 8,  15, 3,  15, 10, 10, 8,  9,  10, 6,  15, 8,  15,
        3,  6, 6, 8,  15, 3,  15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 3,  15, 15, 8,
    };

    std::array<P, 16> pixels{};
    if (!block[0])
        return pixels; // Reserved block decodes to transparent black.
    const U mode = std::countr_zero(U(block[0]));
    const Mode m = modes[mode];
    U bit = mode + 1;
    auto read = [&](U count) {
        // Each field is at most eight bits and the mode consumes exactly 128.
        const U offset = bit / 8, shift = bit % 8;
        U value = block[offset];
        if (shift + count > 8)
            value |= U(block[offset + 1]) << 8;
        bit += count;
        return (value >> shift) & ((1u << count) - 1);
    };
    const U id = read(m.partitionBits);
    const U partition = m.sets == 1 ? 0 : m.sets == 2 ? subsets2[id] : three[id];
    const U rotation = m.second ? read(2) : 0;
    const bool swapIndices = mode == 4 && read(1);
    const bool pbits = mode != 2 && mode != 4 && mode != 5;
    const U channels = m.alpha ? 4 : 3;
    P ends[6]{};
    for (U c = 0; c < channels; ++c)
        for (U e = 0; e < 2 * m.sets; ++e)
            ends[e][c] = byte(read(c == 3 ? m.alpha : m.rgb));
    U low = 0;
    for (U e = 0; e < 2 * m.sets; ++e) {
        if (pbits && (mode != 1 || !(e & 1)))
            low = read(1);
        for (U c = 0; c < channels; ++c) {
            const U n = (c == 3 ? m.alpha : m.rgb) + pbits;
            const U v = ((U(ends[e][c]) << pbits) | low) << (8 - n);
            ends[e][c] = byte(v | (v >> n));
        }
        if (!m.alpha)
            ends[e][3] = 255;
    }
    static constexpr byte weights[3][16] = {{0, 21, 43, 64},
                                            {0, 9, 18, 27, 37, 46, 55, 64},
                                            {0, 4, 9, 13, 17, 21, 26, 30, 34, 38, 43, 47, 51, 55, 60, 64}};
    U primary[16];
    for (U i = 0; i < 16; ++i) {
        const bool anchor =
            !i || (m.sets == 2 && i == anchorBC[id]) || (m.sets == 3 && (i == anchor3a[id] || i == anchor3b[id]));
        primary[i] = weights[m.index - 2][read(m.index - anchor)];
    }
    for (U i = 0; i < 16; ++i) {
        U rgb = primary[i], alpha = m.second ? weights[m.second - 2][read(m.second - !i)] : rgb;
        if (swapIndices)
            std::swap(rgb, alpha);
        const U e = 2 * ((partition >> (2 * i)) & 3);
        auto &p = pixels[i];
        for (U c = 0; c < 4; ++c) {
            const U w = c == 3 ? alpha : rgb;
            p[c] = byte((ends[e][c] * (64 - w) + ends[e + 1][c] * w + 32) >> 6);
        }
        if (rotation)
            std::swap(p[3], p[rotation - 1]);
        std::swap(p[0], p[2]); // BGRA
    }
    return pixels;
}
#include "texture.inc"
U Output::choose(U w,U h,U count)const{
    if(mip==UINT32_MAX)return texture::level(w,h,count,edge);
    check(mip<count&&count<=32);return mip;
}
// Some DX10 array writers set only the legacy cube bits and leave
// a stale row pitch. Require an exact match to all six faces per layer.
bool ddsTightCube(B b) {
    if(b.size()<148 || (le(b,112)&0xfe00)!=0xfe00 || le(b,28)>1 || le(b,128)!=28)return false;
    U layers=le(b,140);
    return layers && layers<=4096 && le(b,16)<=65536 && le(b,12)<=65536 &&
           size_t(le(b,12))*le(b,16)*24*layers==b.size()-148;
}
void dds(B b, Output &o) {
    check(le(b, 4) == 124 && le(b, 76) == 32);
    auto w = le(b, 16), h = le(b, 12), flags = le(b, 80), bits = le(b, 88);
    unsigned bc = 0;
    bool associated=false;
    texture::Codec codec{};
    bool snorm = false;
    size_t offset = 128;
    U masks[]{le(b, 100), le(b, 96), le(b, 92), (flags & 1) ? le(b, 104) : 0};
    // DDS arrays store complete mip chains consecutively per face.
    U count=std::max(1u,le(b,28));
    U depth=std::max(1u,le(b,24));
    check(depth<=65536);
    auto select=[&](auto bytes){
        if(o.mip==UINT32_MAX&&!o.face)return;
        check(count<=32);
        U mip=o.choose(w,h,count);
        if (depth>1) {
            check(o.face<texture::dim(depth,mip));
            for (U i=0;i<mip;i++) offset+=bytes(i)*texture::dim(depth,i);
            offset+=bytes(mip)*o.face;
            w=texture::dim(w,mip);h=texture::dim(h,mip);
            return;
        }
        size_t chain=0;
        for(U j=0;j<count;j++){
            size_t n=bytes(j);
            if(j<mip)offset+=n;
            chain+=n;
        }
        offset+=chain*o.face;
        w=texture::dim(w,mip);h=texture::dim(h,mip);
        o.info.width=w;o.info.height=h;
    };
    if (flags & 4) {
        auto code = slice(b, 84, 4);
        snorm = is(code, "BC4S") || is(code, "BC5S");
        if (is(code, "DXT1"))
            bc = 1;
        else if (is(code, "DXT2")||is(code, "DXT3")){
            bc=2;associated=code[3]=='2';
        }else if (is(code, "DXT4")||is(code, "DXT5")){
            bc=3;associated=code[3]=='4';
        }
        else if (is(code, "ATI1") || is(code, "BC4U") || is(code, "BC4S"))
            bc = 4;
        else if (is(code, "ATI2") || is(code, "BC5U") || is(code, "BC5S"))
            bc = 5;
        else if (is(code, "DX10")) {
            auto dx = le(b, 128);
            offset += 20;
            snorm = dx == 81 || dx == 84;
            check(le(b,132)==3||le(b,132)==4||!le(b,132));
            associated=(le(b,144)&7)==2;
            if(associated)check((dx>=70&&dx<=78)||(dx>=97&&dx<=99));
            if (dx==6) codec={texture::RGB32F};
            else if (dx==13||dx==14) codec={texture::RGBA16S};
            else if (dx==31||dx==32) codec={texture::RGBA8S};
            else if (dx==37||dx==38) codec={texture::RG16S};
            else if (dx==51||dx==52) codec={texture::RG8S};
            else if (dx==58||dx==59) codec={texture::R16S};
            else if (dx==63) codec={texture::S8};
            else if (dx==85) codec={texture::R565};
            else if (dx==86) codec={texture::B5551};
            else if (dx==115) codec={texture::B4444};
            else if (dx==11||dx==12) codec={texture::U16x4};
            else if (dx==16) codec={texture::RG32F};
            else if (dx==34) codec={texture::RG16F};
            else if (dx==35||dx==36) codec={texture::RG16};
            else if (dx==24||dx==25) codec={texture::RGB10};
            else if (dx==26) codec={texture::F11};
            else if (dx==41) codec={texture::H32};
            else if (dx==54) codec={texture::H16};
            else if (dx==67) codec={texture::RGB9};
            else if (dx == 2)
                codec = {texture::F32};
            else if (dx == 10)
                codec = {texture::F16};
            else if (dx == 49 || dx == 50)
                codec = {texture::RG};
            else if (dx == 57 || dx == 56)
                codec = {texture::U16};
            else if (dx == 61 || dx == 62)
                codec = {texture::L};
            else if (dx == 64)
                codec = {texture::S8};
            else if (dx == 65)
                codec = {texture::A};
            else if (dx >= 133 && dx <= 187 && dx % 4 != 0)
                codec = texture::astcSize((dx - 133) / 4);
            else if (dx == 70 || dx == 71 || dx == 72)
                bc = 1;
            else if (dx == 73 || dx == 74 || dx == 75)
                bc = 2;
            else if (dx == 76 || dx == 77 || dx == 78)
                bc = 3;
            else if (dx == 79 || dx == 80 || dx == 81)
                bc = 4;
            else if (dx == 82 || dx == 83 || dx == 84)
                bc = 5;
            else if (dx >= 94 && dx <= 96) {
                bc = 6;
                snorm = dx == 96;
            } else if (dx >= 97 && dx <= 99)
                bc = 7;
            else {
                check(dx == 28 || dx == 29 || dx == 30 || dx == 87 || dx == 91 || dx == 88 || dx == 93);
                bits = 32;
                masks[0] = dx <= 30 ? 0xff0000 : 255;
                masks[1] = 0xff00;
                masks[2] = dx <= 30 ? 255 : 0xff0000;
                masks[3] = (dx == 88 || dx == 93) ? 0 : 0xff000000;
            }
        } else if (is(code, "AS")) {
            for (auto &sz : texture::footprints)
                if (code[2] == 48 + sz[0] && code[3] == 48 + sz[1])
                    codec = {texture::ASTC, sz[0], sz[1]};
            check(codec.type != 0);
        } else if (is(code, "ATC "))
            codec = {texture::ATC};
        else if (is(code, "ATCI"))
            codec = {texture::ATCI};
        else if (is(code, "ATCE") || is(code, "ATCA"))
            codec = {texture::ATCE};
        else if (is(code, "PTC2"))
            codec = {texture::PV2};
        else if (is(code, "PTC4"))
            codec = {texture::PV4};
        else if (is(code, "ETC "))
            codec = {texture::ETC};
        else if (le(code, 0) == 23)
            codec = {texture::R565};
        else if (le(code, 0) == 25)
            codec = {texture::B5551};
        else
            check(false);
    } else if (bits == 8 && (((flags & 0x20000) && masks[2] == 255) ||
                             ((flags & 2) && le(b,104)==255))) {
        // Show an alpha-only texture as a visible opacity map.
        if (!o.init("DDS", w, h))
            return;
        U pitch = (le(b, 8) & 8) ? le(b, 20) : w;
        check(pitch >= w);
        select([&](U i){return size_t(i?texture::dim(w,i):pitch)*texture::dim(h,i);});
        if(o.mip!=UINT32_MAX&&o.mip)pitch=w;
        auto samples = o.payload(b, offset, size_t(h) * pitch);
        o.allocate();
        for (U y = 0; y < h; y++)
            for (U x = 0; x < w; x++) {
                auto a = samples[size_t(y) * pitch + x];
                o.put(size_t(y) * w + x, {a, a, a, 255});
            }
        return;
    } else
        check((flags & 64) != 0);
    if (!o.init("DDS", w, h))
        return;
    if (bc || codec.type) {
        if (bc)
            codec.type = snorm ? bc == 6 ? 16 : bc + 4 : bc;
        select([&](U i){return codec.size(texture::dim(w,i),texture::dim(h,i));});
        U mip = 0;
        if (o.mip==UINT32_MAX && o.edge && (le(b, 8) & 0x20000) && le(b, 28) <= std::bit_width(std::max(w, h)) && le(b, 28) > 1) {
            auto selected = texture::level(w, h, le(b, 28), o.edge);
            size_t pos = offset;
            for (U i = 0; i < selected; i++)
                pos += codec.size(texture::dim(w, i), texture::dim(h, i))*texture::dim(depth,i);
            if (pos + codec.size(texture::dim(w, selected), texture::dim(h, selected)) <= o.length(b)) {
                offset = pos;
                mip = selected;
            }
        }
        w = texture::dim(w, mip);
        h = texture::dim(h, mip);
        texture::surface(o, o.payload(b, offset, codec.size(w, h)), w, h, codec);
        if(associated){
            // DXT2/4 and explicitly associated DX10 blocks store RGB
            // after alpha. The area integrator expects straight pixels.
            for(size_t i=0;i<o.im.pixels.size();i+=4){
                auto* p=o.im.pixels.data()+i;
                U a=p[3];
                if(a==255)continue;
                for(U k=0;k<3;++k)p[k]=a?byte(std::min(255u,(p[k]*255u+a/2)/a)):0;
            }
        }
        return;
    }
    {
        check((bits == 16 || bits == 24 || bits == 32) && masks[0] && masks[1] && masks[2]);
        U pitch = (le(b, 8) & 8) ? le(b, 20) : w * (bits / 8);
        if(offset==148 && ddsTightCube(b))pitch=w*4;
        check(pitch >= w * (bits / 8));
        U basePitch=pitch;
        select([&](U i){return size_t(i?texture::dim(w,i)*(bits/8):basePitch)*texture::dim(h,i);});
        if(o.mip!=UINT32_MAX&&o.mip)pitch=w*(bits/8);
        auto data = o.payload(b, offset, size_t(pitch) * h);
        if (bits == 32 && pitch == 4 * w && masks[1] == 0xff00 && (!masks[3] || masks[3] == 0xff000000) &&
            ((masks[0] == 255 && masks[2] == 0xff0000) || (masks[2] == 255 && masks[0] == 0xff0000))) {
            texture::surface(o, data, w, h,
                             {masks[0] == 255 ? (masks[3] ? texture::BGRA : texture::BGRX)
                                              : (masks[3] ? texture::RGBA : texture::RGBX)});
            return;
        }
        U shifts[4]{}, maxima[4]{}, used = 0;
        for (U i = 0; i < 4; i++)
            if (masks[i]) {
                shifts[i] = std::countr_zero(masks[i]);
                maxima[i] = masks[i] >> shifts[i];
                check(maxima[i] <= 65535 && !(maxima[i] & (maxima[i] + 1)) && !(used & masks[i]));
                used |= masks[i];
            }
        o.allocate();
        for (U y = 0; y < h; y++)
            for (U x = 0; x < w; x++) {
                auto v = le(data, size_t(pitch) * y + x * (bits / 8), bits / 8);
                P p{0, 0, 0, 255};
                for (U i = 0; i < 4; i++)
                    if (masks[i])
                        p[i] = scale((v & masks[i]) >> shifts[i], maxima[i]);
                o.put(size_t(y) * w + x, p);
            }
        return;
    }
}
void av1(B b, Output &o, bool ivf) {
    if (ivf) {
        check(le(b, 4, 2) == 0 && le(b, 6, 2) == 32 && is(slice(b, 8, 4), "AV01"));
        b = slice(b, 44, le(b, 32));
    }
    Av1Sequence s{};
    Av1FramePrefix frame{};
    bool header = false, found = false;
    for (auto obu : parse_av1_obus(b)) {
        if (found && (obu.type == 1 || obu.type == 2 || obu.type == 3 || obu.type == 6)) {
            b = b.first(obu.offset);
            break;
        }
        auto payload = b.subspan(obu.payload_offset, obu.payload_size);
        if (obu.type == 1) {
            check(!header);
            s = parse_av1_sequence(payload);
            header = true;
        }
        if (obu.type == 3 || obu.type == 6) {
            check(header);
            frame = parse_av1_frame_prefix(payload, s);
            found = true;
        }
    }
    check(found);
    if (o.init(ivf ? "IVF/AV1" : "AV1", frame.upscaled_width, frame.height))
        o.im = av1_to_bgra(decode_av1_native_raster(b), true);
}
void dib(B b, Output &o) {
    const U size=le(b,0);
    const bool core=size==12;
    U w=le(b,4,core?2:4), h=le(b,core?6:8,core?2:4);
    const bool shortHeader=core||size==16;
    U bits=le(b,core?10:14,2), mode=shortHeader?0:le(b,16), entries=shortHeader?0:le(b,32);
    if (h >> 31)
        h = 0 - h;
    if (!o.init("DIB", w, h))
        return;
    if (bits <= 8 && !entries)
        entries = 1u << bits;
    size_t off = 14 + size + size_t(entries) * (core?3:4);
    if (size == 40 && (mode == 3 || mode == 6))
        off += mode == 6 ? 16 : 12;
    check(off <= b.size() + 14);
    std::vector<byte> file(14 + b.size());
    file[0] = 'B';
    file[1] = 'M';
    for (unsigned i = 0; i < 4; i++) {
        file[2 + i] = byte(file.size() >> (8 * i));
        file[10 + i] = byte(off >> (8 * i));
    }
    std::copy(b.begin(), b.end(), file.begin() + 14);
    o.im = decode_bmp(file);
}
void sun(B b, Output &o) {
    U w = be(b, 4), h = be(b, 8), bits = be(b, 12), mode = be(b, 20), map = be(b, 24), size = be(b, 28);
    check((bits == 1 || bits == 8 || bits == 24 || bits == 32) && mode <= 3 &&
          ((!map && !size) || (map == 1 && bits <= 8 && size && size % 3 == 0 && size <= 768)));
    if (!o.init("RAS", w, h))
        return;
    auto pal = slice(b, 32, size);
    Reader data{b, 32 + size};
    U run = 0;
    byte value = 0;
    U pitch = ((w * bits + 15) / 16) * 2;
    std::vector<byte> row(pitch);
    o.allocate();
    for (U y = 0; y < h; y++) {
        for (auto &a : row) {
            if (run)
                --run;
            else {
                value = data.take();
                if (mode == 2 && value == 128) {
                    run = data.take();
                    if (run)
                        value = data.take();
                }
            }
            a = value;
        }
        for (U x = 0; x < w; x++) {
            P p{0, 0, 0, 255};
            if (bits <= 8) {
                U i = bits == 8 ? row[x] : ((row[x / 8] >> (7 - x % 8)) & 1);
                if (size) {
                    check(i < size / 3);
                    for (U j = 0; j < 3; j++)
                        p[2 - j] = pal[j * (size / 3) + i];
                } else
                    p[0] = p[1] = p[2] = byte(bits == 1 ? 255 - 255 * i : i);
            } else {
                auto ptr = row.data() + x * (bits / 8) + (bits == 32 ? 1 : 0);
                std::memcpy(p.data(), ptr, 3);
                if (mode == 3)
                    std::swap(p[0], p[2]);
            }
            o.put(size_t(y) * w + x, p);
        }
    }
    check(!run);
}
void sgi(B b, Output &o) {
    U w = be(b, 6, 2), h = be(b, 8, 2), channels = be(b, 10, 2), size = b[3];
    check(b[2] <= 1 && (size == 1 || size == 2) && channels && channels <= 4 && be(b, 104) == 0 &&
          b.size() >= 512);
    if (!o.init("SGI", w, h))
        return;
    o.allocate();
    for (U c = 0; c < channels; c++)
        for (U y = 0; y < h; y++) {
            size_t index = size_t(c) * h + y;
            B line = b[2] ? slice(b, be(b, 512 + 4 * index), be(b, 512 + 4 * (index + channels * h)))
                          : slice(b, 512 + index * w * size, w * size);
            size_t pos = 0;
            auto next = [&]() {
                auto v = be(line, pos, size);
                pos += size;
                return v;
            };
            auto sample = [&]() { return scale(next(), size == 1 ? 255 : 65535); };
            auto p = o.im.pixels.data() + size_t(h - 1 - y) * w * 4;
            U x = 0;
            while (x < w) {
                U code = b[2] ? next() : 128, n = b[2] ? code & 127 : w;
                check(n && n <= w - x);
                byte v = 0;
                if (!(code & 128))
                    v = sample();
                for (U j = 0; j < n; j++, x++, p += 4) {
                    if (code & 128)
                        v = sample();
                    if (!c)
                        p[3] = 255;
                    if (channels < 3) {
                        if (!c)
                            p[0] = p[1] = p[2] = v;
                        else
                            p[3] = v;
                    } else
                        p[c == 3 ? 3 : 2 - c] = v;
                }
            }
            if (b[2])
                check(!next());
        }
}
// X11 bitmap source syntax. Only explicit bytes or words are data.
void xpm(B b, Output &o) {
    check(b.size()<=64*1024*1024);
    S input(reinterpret_cast<const char*>(b.data()),b.size());
    bool plain=input.starts_with("! XPM2");
    bool closed=false;
    auto line=[&](){
        while(!input.empty()){
            auto end=input.find('\n');
            auto s=input.substr(0,end);
            input.remove_prefix(std::min(input.size(),s.size()+1));
            if(s.ends_with('\r'))s.remove_suffix(1);
            if(plain){
                if(s.starts_with('!'))continue;
                return s;
            }
            s.remove_prefix(std::min(s.size(),s.find_first_not_of(" \t")));
            if(!s.starts_with('"'))continue;
            s.remove_prefix(1);
            auto quote=s.find('"');
            check(quote!=S::npos&&s.substr(0,quote).find('\\')==S::npos);
            closed=s.substr(quote).starts_with("\"};");
            return s.substr(0,quote);
        }
        throw std::runtime_error("Missing XPM data");
    };
    auto next=[](S& s){
        s.remove_prefix(std::min(s.size(),s.find_first_not_of(" \t")));
        auto v=s.substr(0,s.find_first_of(" \t"));
        s.remove_prefix(v.size());
        return v;
    };
    auto header=line();
    auto number=[&](){
        auto t=next(header);
        unsigned n{};
        auto [p,error]=::cpv::read_number(t.data(),t.data()+t.size(),n);
        check(error==std::errc{}&&p==t.data()+t.size());
        return n;
    };
    unsigned w=number(),h=number(),colors=number(),cpp=number();
    check(colors&&colors<=65536&&cpp&&cpp<=8);
    if(!o.init("XPM",w,h))return;
    auto color=[](S value)->P{
        if(value.starts_with('#')){
            value.remove_prefix(1);
            check(value.size()&&value.size()<=12&&value.size()%3==0);
            auto n=value.size()/3;
            P pixel{0,0,0,255};
            for(int k=2;k>=0;--k){
                unsigned v=0;
                auto [p,error]=::cpv::read_number(value.data(),value.data()+n,v,16);
                check(error==std::errc{}&&p==value.data()+n);
                pixel[k]=scale(v,(1u<<(n*4))-1);
                value.remove_prefix(n);
            }
            return pixel;
        }
        check(!value.empty()&&value.size()<32);
        std::string name(value);
        for(char& c:name)if(c>='A'&&c<='Z')c=char(c+32);
        if(name=="none")return {};
        constexpr std::pair<S,unsigned> names[]{
            {"black",0},{"white",0xffffff},{"red",0xff0000},{"green",0x00ff00},
            {"blue",0x0000ff},{"cyan",0x00ffff},{"yellow",0xffff00},{"magenta",0xff00ff},
            {"gray",0xbebebe},{"grey",0xbebebe},{"orange",0xffa500},{"purple",0xa020f0},
            {"navy",0x000080},{"brown",0xa52a2a},{"pink",0xffc0cb},{"gold",0xffd700}
        };
        for(auto [key,v]:names)if(name==key)return {byte(v),byte(v>>8),byte(v>>16),255};
        throw std::runtime_error("Unsupported XPM color");
    };
    std::map<S,P> palette;
    for(unsigned i=0;i<colors;++i){
        auto s=line();
        check(s.size()>cpp&&s.size()<4096);
        auto key=s.substr(0,cpp);
        s.remove_prefix(cpp);
        S selected;
        while(!s.empty()){
            auto field=next(s);
            auto v=next(s);
            if(field=="c"){selected=v;break;}
            if(field=="g"||field=="m")selected=v;
        }
        check(palette.emplace(key,color(selected)).second);
    }
    o.allocate();
    for(unsigned y=0;y<h;++y){
        // Some theme pixmaps explicitly end their array one line early.
        // Leave that row transparent, but reject arbitrary truncation.
        if(closed&&y&&y+1==h&&input.find_first_not_of(" \t\r\n")==S::npos)break;
        auto s=line();
        check(s.size()>=w*cpp&&s.size()%cpp==0);
        for(unsigned x=0;x<w;++x){
            auto it=palette.find(s.substr(x*cpp,cpp));
            check(it!=palette.end());
            o.put(size_t(y)*w+x,it->second);
        }
    }
}
void xbm(B b, Output &o) {
    S s(reinterpret_cast<const char *>(b.data()), b.size());
    auto skip = [&]() { s.remove_prefix(std::min(s.size(), s.find_first_not_of(" ,\t\n\r"))); };
    auto token = [&]() {
        skip();
        auto t = s.substr(0, s.find_first_of(" ,\t\n\r"));
        s.remove_prefix(t.size());
        return t;
    };
    auto value = [&](int base) {
        U n = 0;
        auto [end, ec] = ::cpv::read_number(s.data(), s.data() + s.size(), n, base);
        check(ec == std::errc{});
        s.remove_prefix(end - s.data());
        return n;
    };
    U w = 0, h = 0;
    for (unsigned i = 0; i < 4 && s.starts_with("#define"); ++i) {
        check(token() == "#define");
        auto id = token();
        skip();
        auto n = value(10);
        skip();
        if (id.ends_with("_width"))
            w = n;
        if (id.ends_with("_height"))
            h = n;
    }
    auto decl = s.substr(0, s.find('{'));
    check(decl.size() < 512 && decl.find("_bits") != S::npos && decl.size() < s.size());
    unsigned bits = decl.find("short") != S::npos ? 16 : 8;
    if (!o.init("XBM", w, h))
        return;
    s.remove_prefix(decl.size() + 1);
    o.allocate();
    for (U y = 0; y < h; ++y)
        for (U x = 0; x < w; x += bits) {
            skip();
            bool hex = s.starts_with("0x") || s.starts_with("0X");
            if (hex)
                s.remove_prefix(2);
            auto v = value(hex ? 16 : 10);
            check(v < (1u << bits));
            for (U i = 0; i < bits && i + x < w; ++i) {
                byte level = (v & (1u << i)) ? 0 : 255;
                o.put(size_t(y) * w + x + i, {level, level, level, 255});
            }
        }
    skip();
    check(s.starts_with("}"));
}
#include "jpeg_ls.inc"
#include "legacy.inc"
#include "texture_pages.inc"
// PGX stores a single JPEG 2000 component in whole 1, 2 or 4 byte
// words. Precision describes the significant low bits, not the stride.
void pgx(B b,Output& o){
    Reader r{b};
    check(r.token()=="PG");
    auto order=r.token();
    check(order=="ML"||order=="LM");
    while(r.ws())++r.pos;
    check(r.pos<b.size());
    const bool negative=b[r.pos]=='-';
    if(negative||b[r.pos]=='+')++r.pos;
    auto bits=r.number(),w=r.number(),h=r.number();
    r.separator();
    check(bits&&bits<=32);
    const unsigned step=bits<=8?1:bits<=16?2:4;
    bool decode=o.init("PGX",w,h);
    B bytes=slice(b,r.pos,size_t(w)*h*step);
    if(!decode)return;
    const U mask=UINT32_MAX>>(32-bits);
    const U bias=negative?(1u<<(bits-1)):0;
    OpaqueRows image(o);
    image.start(true);
    size_t pos=0;
    for(U y=0;y<h;++y){
        auto dst=image.line(y);
        for(U x=0;x<w;++x,pos+=step,dst+=4){
            U v=step==1?bytes[pos]:order=="ML"?be(bytes,pos,step):le(bytes,pos,step);
            auto value=(v&mask)^bias;
            dst[0]=dst[1]=dst[2]=byte((std::uint64_t(value)*255+mask/2)/mask);
            dst[3]=255;
        }
        image.finish(y);
    }
}

// Casio QV directory, big-endian lengths. A type 2 record is a small
// preview, never the primary photo. QV-10 series stores three independent
// entropy scans with two quantizers and the standard Huffman tables.
void casio(B b,Output& o){
    auto n=be(b,4,2);
    check(n&&n<=64);
    size_t offset=6+n*16;
    B jpeg,scans;
    bool qv10=false;
    for(unsigned i=0;i<n;++i){
        auto entry=slice(b,6+16*i,16);
        auto item=slice(b,offset,be(entry,2));
        offset+=item.size();
        switch(be(entry,0,2)){
        case 1:qv10=item.size()>=23&&is(item.subspan(11),"QV-10 series");break;
        case 3:check(scans.empty());scans=item;break;
        case 12:check(jpeg.empty());jpeg=item;break;
        }
    }
    if(!jpeg.empty()){
        check(scans.empty()&&be(jpeg,0,2)==0xffd8);
        size_t at=2;
        while(at<jpeg.size()){
            check(jpeg[at++]==255);
            while(at<jpeg.size()&&jpeg[at]==255)++at;
            check(at<jpeg.size());
            auto marker=jpeg[at++];
            auto len=be(jpeg,at,2);
            check(len>=2);
            auto segment=slice(jpeg,at,len);
            if(marker==192||marker==193||marker==194){
                U w=be(segment,5,2),h=be(segment,3,2);
                if(!o.init("CAM",w,h))return;
                unsigned scale=1;
                while(o.edge&&scale<8&&std::max(w,h)>=2*scale*o.edge)scale*=2;
                o.im=decode_jpeg_reduced(jpeg,scale);
                check(o.im.width==(w+scale-1)/scale&&o.im.height==(h+scale-1)/scale);
                return;
            }
            check(marker!=218&&marker!=217);
            at+=len;
        }
        check(false);
    }
    check(qv10&&be(scans,0,2)==3);
    auto y=be(scans,2,2),u=be(scans,4,2),v=be(scans,6,2);
    check(y&&u&&v&&scans.size()==136+y+u+v);
    if(!o.init("CAM",480,240))return;
    std::vector<byte> stream{255,216,255,219,0,132,0};
    stream.reserve(scans.size()+512);
    stream.insert(stream.end(),scans.begin()+8,scans.begin()+72);
    stream.push_back(1);
    stream.insert(stream.end(),scans.begin()+72,scans.begin()+136);
    stream.insert(stream.end(),{255,192,0,17,8,0,240,1,224,3,1,0x32,0,2,17,1,3,17,1});
    auto tables=jpeg_standard_tables();
    stream.insert(stream.end(),{255,196,byte((tables.size()+2)>>8),byte(tables.size()+2)});
    stream.insert(stream.end(),tables.begin(),tables.end());
    size_t pos=136;
    for(unsigned i=1;i<=3;++i){
        auto scan=slice(scans,pos,be(scans,2*i,2));
        stream.insert(stream.end(),{255,218,0,8,1,byte(i),byte(i==1?0:17),0,63,0});
        stream.insert(stream.end(),scan.begin(),scan.end());
        pos+=scan.size();
    }
    stream.insert(stream.end(),{255,217});
    o.im=decode_bmp_jpeg(stream,480,240);
}


#include "qoir.inc"
#include "plot.inc"
#include "film_fax.inc"
void read(B b, Output &o) {
    if (b.size() < 4)
        return;
    check(science::within_viewer_limit(b));
    S prefix(reinterpret_cast<const char *>(b.data()), std::min<size_t>(b.size(), 4096));
    if (prefix.starts_with("QOIR"))return qoir::decode(b,o);
    if (prefix.starts_with("SFW9"))return filmWorks(b,o);
    if (plot::hpSignature(prefix)||plot::dxfSignature(prefix)) {
        check(b.size()<=32u*1024*1024);
        S file(reinterpret_cast<const char*>(b.data()),b.size());
        if (plot::dxfSignature(prefix))plot::DXF{}.read(file,o);
        else plot::hpgl(file,o);
        return;
    }
    if (prefix.starts_with("\x07 MM"))return casio(b,o);
    if (prefix.starts_with("PG ")||prefix.starts_with("PG\t"))return pgx(b,o);
    if (jls::signature(b))return jls::read(b,o);
    if (legacy::read(b,o))return;
    if(scene_signature(b)){
        auto s=parse_scene(b);
        o.info=s.info;
        if(o.decode)o.im=s.poster(o.edge);
    }else if (has_svg_signature(b))
        o.info = read_svg(b, o.decode ? &o.im : nullptr, o.edge);
    else if (jxr_signature(b)) {
        bool preview=false;
        o.info=read_jxr(b,o.decode?&o.im:nullptr,o.edge?&preview:nullptr,o.edge);
    }
    else if (is(b,"/* XPM */")||is(b,"/* XPM:")||is(b,"! XPM2"))
        xpm(b,o);
    else if (is(b, "#define") && prefix.find("_width") != S::npos)
        xbm(b, o);
    else if (be(b, 0) == 0x59a66a95)
        sun(b, o);
    else if (be(b, 0, 2) == 474 && b.size() >= 512 && b[2] <= 1)
        sgi(b, o);
    else if (b.size() >= 12 && le(b,0)==12 && le(b,8,2)==1 &&
             (le(b,10,2)==1 || le(b,10,2)==4 || le(b,10,2)==8 || le(b,10,2)==24))
        dib(b,o);
    else if (b.size() >= 16 && le(b,0)==16 && le(b,12,2)==1 &&
             (le(b,14,2)==1 || le(b,14,2)==4 || le(b,14,2)==8 || le(b,14,2)==24))
        dib(b,o);
    else if (b.size() >= 40 &&
             (le(b, 0) == 64 || le(b, 0) == 40 || le(b, 0) == 52 || le(b, 0) == 56 || le(b, 0) == 108 || le(b, 0) == 124) &&
             le(b, 12, 2) == 1)
        dib(b, o);
    else if(texture::read_container(b,o))return;
    else if (is(b, "DDS "))
        dds(b, o);
    else if (is(b, "qoif"))
        qoi(b, o);
    else if (is(b, "icns"))
        icns(b, o);
    else if (is(b, "farbfeld")) {
        auto w = be(b, 8), h = be(b, 12);
        if (o.init("farbfeld", w, h)) {
            auto pixels = slice(b, 16, size_t(w) * h * 8);
            o.allocate();
            for (size_t i = 0; i < pixels.size() / 8; i++) {
                auto channel = [&](U j) { return scale(be(pixels, i * 8 + 2 * j, 2), 65535); };
                o.put(i, {channel(2), channel(1), channel(0), channel(3)});
            }
        }
    } else if (b[0] == 'P' && ((b[1] >= '1' && b[1] <= '7') || b[1] == 'F' || b[1] == 'f') &&
               Reader{b, 2}.ws())
        netpbm(b, o);
    else if (le(b, 0) == 0x3ade68b1)
        pcx(b, o, true);
    else if (b[0] == 10 && b[1] <= 5 && b[2] <= 1 && (b[3] == 1 || b[3] == 2 || b[3] == 4 || b[3] == 8) &&
             b.size() >= 128 && b[64] == 0 && b[65] && b[65] <= 4)
        pcx(b, o, false);
    else if ((le(b, 0) == 65536 || le(b, 0) == 131072) && b.size() >= 22 && le(b, 4, 2) && b[9] == 0 &&
             le(b, 18) >= 22 && le(b, 18) < b.size())
        icon(b, o);
    else if (is(b, "DKIF"))
        av1(b, o, true);
    else if ((b[0] & 251) == 10 || (b[0] == 18 && !b[1] && (b[2] & 251) == 10))
        av1(b, o, false);
}
} // namespace
std::vector<std::uint8_t> decompress_zstd(std::span<const std::uint8_t> b, unsigned n) {
    return texture::zstd(b,n);
}
Image decode_pdf_jbig2(B b, unsigned width, unsigned height, unsigned edge) {
    auto scene = legacy::jb2::document(b,true);
    check(scene.pages == 1 && scene.info.width == width && scene.info.height == height);
    return scene.draw(0,edge);
}
std::vector<std::uint8_t> pdf_jbig2_mask(B b, unsigned w, unsigned h, unsigned factor) {
    auto doc=legacy::jb2::parse(b,true);
    check(doc.pages.size()==1 && doc.pages[0].w==w && doc.pages[0].h==h);
    check(factor==1 || factor==2 || factor==4 || factor==8);
    auto bits=doc.render(0).bits;
    // Consume the full footprint of each reduced pixel. Centre sampling
    // drops hairlines in small text. Reuse the one-byte canvas in place.
    if(factor==1){
        for(auto& bit:bits)bit=bit?255:0;
    }else{
        size_t dst=0;
        for(unsigned y=0;y<h;y+=factor)for(unsigned x=0;x<w;x+=factor){
            unsigned count=0,rows=std::min(factor,h-y),cols=std::min(factor,w-x);
            for(unsigned j=0;j<rows;++j){
                auto row=bits.data()+size_t(y+j)*w+x;
                for(unsigned i=0;i<cols;++i)count+=row[i];
            }
            const unsigned area=rows*cols;
            bits[dst++]=byte((255*count+area/2)/area);
        }
        bits.resize(dst);
    }
    return bits;
}
bool collection_signature(B b) noexcept {return legacy::flif::animated(b)||is(b,"Sfff")||is(b,"PCD_OPA")||(b.size()>=6&&is(b,"BPG\373")&&(b[5]&1))||texture::indexed(b)||is(b,"\227JB2\r\n\032\n")||legacy::brushSignature(b);}
Scene parse_collection(B b) {if(legacy::flif::animated(b))return legacy::flif::sequence(b);if(is(b,"Sfff"))return faxPages(b);if(is(b,"PCD_OPA"))return legacy::contactSheet(b);if(is(b,"BPG\373"))return legacy::bpgSequence(b);if(texture::indexed(b))return texture::pages(b);return is(b,"\227JB2\r\n\032\n")?legacy::jb2::document(b):legacy::brushes(b);}
ExtraImageInfo texture_thumbnail(TextureStream source, unsigned edge, Image &image) {
    check(source.length >= 4096 && source.length <= UINT32_MAX && edge && edge <= 1024);
    std::array<byte, 4096> header;
    source.read(source.context, 0, header);
    Output o{{}, {}, true, edge, &source};
    if(is(header,"PCD_OPA")||is(B(header).subspan(2048),"PCD_IPI"))legacy::pcd(header,o);
    else if (is(header,"sB") && le(header,4,2)==77 && header[20])texture::basis(header,o);
    else if (is(header, "DDS "))
        dds(header, o);
    else if (is(header, "BLP1") || is(header, "BLP2"))
        texture::blp(header, o, header[3] == '2');
    else if(is(header,"\xabKTX 11\xbb\r\n\x1a\n")||is(header,"\xabKTX 20\xbb\r\n\x1a\n"))texture::ktx(header,o,header[5]=='2');
    else if(le(header,0)==0x465456)texture::vtf(header,o);
    else if(le(header,0)==0x03525650)texture::pvr(header,o,false);
    check(o.im.width&&o.im.height);
    image=std::move(o.im);
    return o.info;
}
bool alternative_raster(B b) noexcept {
    // Recognizable DEC control strings can go straight to the checked
    // decoder instead of repeating its complete geometry pass in extra_info.
    return is(b,"\033P")||(b.size()>=2&&b[0]==144&&(b[1]==113||(b[1]>=48&&b[1]<=59)))||
        jls::signature(b)||legacy::boxed(b);
}
void decode_jls_plane(B b,std::span<byte> words,unsigned precision,unsigned width){
    check(!words.empty()&&jls::signature(b));
    Output out{{},{},true,0};
    jls::read(b,out,words,precision,width);
}
ExtraImageInfo extra_info(B b) {
    Output o{{}, {}, false, 0};
    read(b, o);
    return o.info;
}
Image decode_extra(B b, unsigned edge) {
    Output o{{}, {}, true, edge};
    read(b, o);
    check(o.im.width && o.im.height);
    return std::move(o.im);
}
} // namespace cpv
