#include "professional_internal.hpp"
#include <cstring>

namespace cpv::pro {
namespace {
// Reuse the exact transfer tables, including the expensive Cineon log curve.
// Initialisation is per depth and mode, shared safely by simultaneous shell requests.
template <unsigned Bits, bool Log> const Bytes &codes() {
    static const Bytes table = [] {
        constexpr unsigned top = (1u << Bits) - 1;
        Bytes out(top + 1);
        const double black = std::pow(10., (95. - 685.) / 300.);
        for (unsigned i = 0; i <= top; ++i) {
            auto v = double(i) / top;
            out[i] = Log ? srgb(float((std::pow(10., (v * 1023. - 685.) / 300.) - black) / (1. - black)))
                         : unit(float(v));
        }
        return out;
    }();
    return table;
}
template <unsigned Bits> const Bytes &transfer(bool log) {
    return log ? codes<Bits, true>() : codes<Bits, false>();
}
} // namespace
// SMPTE ST 268 and Kodak Cineon. Select the first complete image element.
// Film scans use the reference 95/685 code values at 10 bits.
Image film(B b, ProfessionalInfo &info, bool render, unsigned edge, ProfessionalView view) {
    const bool cin = match(b, "\x80\x2a\x5f\xd7") || match(b, "\xd7\x5f\x2a\x80");
    require(cin || match(b, "SDPX") || match(b, "XPDS"), "Unknown professional image");
    bool le = cin ? b[0] == 0xd7 : b[0] == 'X';
    auto u32 = [&](Size p) { return dword(b, p, le); };
    auto u16 = [&](Size p) { return word(b, p, le); };
    const unsigned header = cin ? 1024 : 1664;
    part(b, 0, header);
    unsigned offset = u32(4), orientation, w, h, channels, depth, packing, padding;
    bool abgr = false, log = cin, yuv = false, pair = false, rec709 = false, planar = false;
    unsigned interleave = 0, planePadding = 0;
    std::array<Size, 4> starts{};
    if (cin) {
        orientation = b[192];
        channels = b[193];
        depth = b[198];
        w = u32(200);
        h = u32(204);
        require((channels == 1 || channels == 3 || channels == 4) && b[680] <= 2 && !b[682] && !b[683],
                "Cineon channel layout");
        for (unsigned i = 1; i < channels; ++i)
            require(b[198 + 28 * i] == depth && u32(200 + 28 * i) == w && u32(204 + 28 * i) == h,
                    "Cineon mixed channels");
        interleave = b[680];
        planePadding = u32(688);
        if (planePadding == 0xffffffffu)
            planePadding = 0;
        unsigned mode = b[681] & 127;
        require((depth == 10 && (mode == 5 || mode == 6 || mode == 0)) || (depth == 8 && mode <= 2) ||
                    ((depth == 12 || depth == 16) && (mode == 0 || mode == 3 || mode == 4)),
                "Cineon packing");
        packing = mode == 0 ? 0 : (mode == 6 || mode == 4) ? 2 : 1;
        padding = u32(684);
    } else {
        orientation = u16(768);
        w = u32(772);
        h = u32(776);
        require(u16(770) >= 1 && u16(770) <= 8 && !u32(780) && !u16(806), "Unsupported DPX encoding");
        auto descriptor = b[800];
        depth = b[803];
        packing = u16(804);
        padding = u32(812);
        yuv = descriptor >= 100 && descriptor <= 103;
        pair = descriptor == 100 || descriptor == 101;
        rec709 = b[802] == 5 || b[802] == 6;
        planar = descriptor >= 1 && descriptor <= 4 && u16(770) >= 3;
        require(descriptor == 50 || descriptor == 51 || descriptor == 52 || descriptor == 6 || yuv || planar,
                "DPX channel layout");
        channels = descriptor == 6                         ? 1
                   : descriptor == 50 || descriptor == 102 ? 3
                   : descriptor == 100                     ? 2
                   : descriptor == 101                     ? 3
                                                           : 4;
        if (pair)
            require(!(w & 1));
        if (planar) {
            channels = u16(770);
            require(channels <= 4);
            for (unsigned i = 0; i < channels; ++i) {
                Size q = 72 * i;
                unsigned id = b[800 + q];
                require(id >= 1 && id <= channels && !starts[id - 1] && !u32(780 + q) && !u16(806 + q) &&
                        (depth!=32||b[801+q]==2) && b[803 + q] == depth && u16(804 + q) == packing && u32(812 + q) == padding);
                auto start = u32(808 + q);
                if (i == 0 && (!start || start == 0xffffffffu))
                    start = offset;
                require(start >= header && start < b.size());
                starts[id - 1] = start;
            }
        }
        abgr = descriptor == 52;
        auto element = u32(808);
        if (element && element != 0xffffffffu)
            offset = element;
        require(packing <= 2 && (depth == 8 || depth == 10 || depth == 12 || depth == 16 ||
                (depth == 32 && !packing && !yuv && b[801] == 2)), "DPX packing");
        log = b[801] == 1 || b[801] == 3;
    }
    geometry(w, h);
    require(orientation < 8 && offset >= header, "Film header");
    if (padding == 0xffffffffu)
        padding = 0;
    Size values = Size(w) * (planar || interleave ? 1 : channels);
    bool packed = (depth == 10 || depth == 12) && !packing;
    Size bytes = depth == 32 ? values * 4
                 : packed        ? 4 * ((values * depth + 31) / 32)
                 : depth == 10 ? 4 * ((values + 2) / 3)
                 : depth == 8  ? values
                               : 2 * values;
    Size stride = bytes + padding;
    // Some 8-bit writers omit the end-of-line field but align each row
    // to a 32-bit boundary. Only infer that form for an exact payload.
    if (!cin && depth == 8 && !padding && u16(770) == 1 && offset <= b.size() &&
        b.size() - offset == h * ((bytes + 3) & ~Size(3)))
        stride = (bytes + 3) & ~Size(3);
    if (!planar)
        for (unsigned c = 0; c < channels; ++c)
            starts[c] = offset + (interleave == 1   ? stride * c
                                  : interleave == 2 ? (stride * h + planePadding) * c
                                                    : 0);
    for (unsigned c = 0; c < channels; ++c)
        require(starts[c] <= b.size() && stride <= b.size() - starts[c] &&
                    (h - 1) <=
                        (b.size() - starts[c] - stride) / (interleave == 1 ? stride * channels : stride),
                "Truncated film raster");
    if (interleave == 1)
        stride *= channels;
    bool transpose = orientation >= 4;
    info = {cin ? "CIN" : "DPX",
            "Uncompressed",
            yuv             ? "YCbCr"
            : channels == 1 ? "Grayscale"
            : log           ? "Log RGB"
                            : "RGB",
            transpose ? h : w,
            transpose ? w : h,
            depth,
            channels};
    if (!render)
        return {};
    Grid g(info.width, info.height, edge);
    unsigned maxCode = depth == 32 ? 0u : (1u << depth) - 1;
    auto read = [&](B line, unsigned i) {
        if (depth == 8)
            return unsigned(line[i]);
        if (packed) {
            unsigned bit = i * depth, shift = bit % 32;
            Size start = 4 * (bit / 32);
            Size q = Size(dword(line, start, le)) << 32;
            if (shift + depth > 32)
                q |= dword(line, start + 4, le);
            return unsigned(q >> (64 - shift - depth)) & maxCode;
        }
        if (depth == 10)
            return (dword(line, 4 * (i / 3), le) >> (20 + (packing == 1 ? 2 : 0) - 10 * (i % 3))) & 1023;
        return (word(line, 2 * i, le) >> (depth == 12 && packing == 1 ? 4 : 0)) & maxCode;
    };
    // Preserve headroom through exposure and scRGB export. The normal
    // integer SDR path below keeps its original code-to-byte tables.
    if (depth == 32 || view.linear || view.shoulder || view.exposure != 1) {
        require(!view.layer && !yuv && (log || b[801] == 2));
        Display display(g, view);
        // Log lookup tables are immutable for each bit depth. Linear
        // integer samples need no table, even for 16-bit thumbnails.
        const auto top=maxCode;
        auto curve=[]<unsigned bits>() -> const float* {
            static const auto table=[] {
                const unsigned maxValue=(1u<<bits)-1;
                const double black=std::pow(10.,(95.-685.)/300.);
                std::vector<float> data(maxValue+1);
                for(unsigned k=0;k<=maxValue;++k)
                    data[k]=float((std::pow(10.,(double(k)/maxValue*1023.-685.)/300.)-black)/(1.-black));
                return data;
            }();
            return table.data();
        };
        auto linear=!log?nullptr:depth==8?curve.template operator()<8>():
            depth==10?curve.template operator()<10>():depth==12?curve.template operator()<12>():
            curve.template operator()<16>();
        for (unsigned j = 0; j < g.image.height; ++j)
            for (unsigned i = 0; i < g.image.width; ++i) {
                unsigned x = transpose ? g.y(j) : g.x(i), y = transpose ? g.x(i) : g.y(j);
                if (orientation & (transpose ? 2 : 1)) x = w - 1 - x;
                if (orientation & (transpose ? 1 : 2)) y = h - 1 - y;
                auto sample = [&](unsigned c) {
                    bool alpha = c == 3;
                    if (alpha && channels < 4) return 1.f;
                    if (channels == 1) c = 0;
                    if (abgr) c = 3 - c;
                    unsigned k = (interleave || planar) ? x : x * channels + c;
                    auto row = b.subspan(starts[c] + stride * y, bytes);
                    if (depth == 32) return std::bit_cast<float>(dword(row, 4 * k, le));
                    unsigned v = read(row, k);
                    return alpha ? float(v) / top : linear ? linear[v] : float(double(v)/top);
                };
                display.store(g.at(i,j),sample(0),sample(1),sample(2),sample(3));
            }
        return std::move(g.image);
    }
    const auto &lut = depth == 8    ? transfer<8>(log)
                      : depth == 10 ? transfer<10>(log)
                      : depth == 12 ? transfer<12>(log)
                                    : transfer<16>(log);
    // Three interleaved components cover almost all film scans. Resolve
    // packing once per row, and read a filled ten-bit RGB word just once.
    if (!transpose && !planar && !interleave && channels == 3 && !yuv && !packed) {
        std::vector<unsigned> columns(g.image.width);
        for (unsigned i = 0; i < columns.size(); ++i)
            columns[i] = (orientation & 1) ? w - 1 - g.x(i) : g.x(i);
        auto renderRows = [&](auto load) {
            for (unsigned j = 0; j < g.image.height; ++j) {
                auto y = (orientation & 2) ? h - 1 - g.y(j) : g.y(j);
                auto line = b.data() + offset + stride * y;
                auto dst = g.at(0, j);
                for (auto x : columns) {
                    load(line, x, dst);
                    dst[3] = 255;
                    dst += 4;
                }
            }
        };
        if (depth == 10) {
            unsigned shift = packing == 1 ? 2 : 0;
            renderRows([&](const Byte *src, unsigned x, Byte *dst) {
                unsigned word32;
                std::memcpy(&word32, src + 4 * x, 4);
                if (le != (std::endian::native == std::endian::little))
                    word32 = std::byteswap(word32);
                word32 >>= shift;
                dst[0] = lut[word32 & 1023];
                dst[1] = lut[(word32 >> 10) & 1023];
                dst[2] = lut[(word32 >> 20) & 1023];
            });
        } else if (depth == 8) {
            renderRows([&](const Byte *src, unsigned x, Byte *dst) {
                for (unsigned c = 0; c < 3; ++c)
                    dst[2 - c] = lut[src[3 * x + c]];
            });
        } else {
            unsigned shift = depth == 12 && packing == 1 ? 4 : 0;
            renderRows([&](const Byte *src, unsigned x, Byte *dst) {
                for (unsigned c = 0; c < 3; ++c) {
                    std::uint16_t sample;
                    std::memcpy(&sample, src + 6 * x + 2 * c, 2);
                    if (le != (std::endian::native == std::endian::little))
                        sample = std::byteswap(sample);
                    dst[2 - c] = lut[(sample >> shift) & maxCode];
                }
            });
        }
        return std::move(g.image);
    }
    for (unsigned j = 0; j < g.image.height; ++j)
        for (unsigned i = 0; i < g.image.width; ++i) {
            unsigned x = transpose ? g.y(j) : g.x(i), y = transpose ? g.x(i) : g.y(j);
            if (orientation & (transpose ? 2 : 1))
                x = w - 1 - x;
            if (orientation & (transpose ? 1 : 2))
                y = h - 1 - y;
            auto line = b.subspan(starts[0] + stride * y, bytes);
            auto dst = g.at(i, j);
            unsigned k = channels * x;
            if (planar || interleave) {
                for (unsigned c = 0; c < 3; ++c) {
                    auto plane = b.subspan(starts[channels == 1 ? 0 : 2 - c] + stride * y, bytes);
                    dst[c] = lut[read(plane, x)];
                }
                dst[3] = channels == 4
                             ? unit(float(read(b.subspan(starts[3] + stride * y, bytes), x)) / maxCode)
                             : 255;
                continue;
            }
            if (yuv) {
                unsigned i = pair ? channels * (x & ~1u) : k;
                float scale = float(1u << (depth - 8));
                float l = (read(line, k + 1) / scale - 16.f) / 219.f;
                float cb = (read(line, i) / scale - 128.f) / 224.f;
                float cr = (read(line, i + (pair ? channels : 2)) / scale - 128.f) / 224.f;
                dst[2] = unit(l + (rec709 ? 1.5748f : 1.402f) * cr);
                dst[1] = unit(l - (rec709 ? .187324f : .344136f) * cb - (rec709 ? .468124f : .714136f) * cr);
                dst[0] = unit(l + (rec709 ? 1.8556f : 1.772f) * cb);
                dst[3] =
                    channels == (pair ? 3u : 4u) ? unit(float(read(line, k + channels - 1)) / maxCode) : 255;
                continue;
            }
            if (channels == 1)
                dst[0] = dst[1] = dst[2] = lut[read(line, k)];
            else
                for (unsigned c = 0; c < 3; ++c)
                    dst[c] = lut[read(line, k + (abgr ? 1 + c : 2 - c))];
            dst[3] = channels == 4 ? unit(float(read(line, k + (abgr ? 0 : 3))) / maxCode) : 255;
        }
    return std::move(g.image);
}
} // namespace cpv::pro
