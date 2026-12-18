#include "professional_internal.hpp"

namespace cpv::pro {
// SMPTE ST 268 and Kodak Cineon. Select the first complete image element.
// Film scans use the reference 95/685 code values at 10 bits.
Image film(B b, ProfessionalInfo &info, bool render, unsigned edge) {
    const bool cin = match(b, "\x80\x2a\x5f\xd7") || match(b, "\xd7\x5f\x2a\x80");
    require(cin || match(b, "SDPX") || match(b, "XPDS"), "Unknown professional image");
    bool le = cin ? b[0] == 0xd7 : b[0] == 'X';
    auto u32 = [&](Size p) { return dword(b, p, le); };
    auto u16 = [&](Size p) { return word(b, p, le); };
    const unsigned header = cin ? 1024 : 1664;
    part(b, 0, header);
    unsigned offset = u32(4), orientation, w, h, channels, depth, packing, padding;
    bool abgr = false, log = cin;
    if (cin) {
        orientation = b[192];
        channels = b[193];
        depth = b[198];
        w = u32(200);
        h = u32(204);
        require((channels == 1 || channels == 3 || channels == 4) && !b[680] && !b[682] && !b[683],
                "Cineon channel layout");
        for (unsigned i = 1; i < channels; ++i)
            require(b[198 + 28 * i] == depth && u32(200 + 28 * i) == w && u32(204 + 28 * i) == h,
                    "Cineon mixed channels");
        unsigned mode = b[681] & 127;
        require((depth == 10 && (mode == 5 || mode == 6)) || (depth == 8 && mode <= 2) ||
                    (depth == 16 && (mode == 0 || mode == 3 || mode == 4)),
                "Cineon packing");
        packing = mode == 6 ? 2 : 1;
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
        require(descriptor == 50 || descriptor == 51 || descriptor == 52 || descriptor == 6,
                "DPX channel layout");
        channels = descriptor == 6 ? 1 : descriptor == 50 ? 3 : 4;
        abgr = descriptor == 52;
        auto element = u32(808);
        if (element && element != 0xffffffffu)
            offset = element;
        require(packing <= 2 && (depth == 8 || depth == 10 || depth == 12 || depth == 16), "DPX packing");
        log = b[801] == 1 || b[801] == 3;
    }
    geometry(w, h);
    require(orientation < 8 && offset >= header, "Film header");
    if (padding == 0xffffffffu)
        padding = 0;
    Size values = Size(w) * channels;
    bool packed = (depth == 10 || depth == 12) && !packing;
    Size bytes = packed        ? 4 * ((values * depth + 31) / 32)
                 : depth == 10 ? 4 * ((values + 2) / 3)
                 : depth == 8  ? values
                               : 2 * values;
    Size stride = bytes + padding;
    // Some 8-bit writers omit the end-of-line field but align each row
    // to a 32-bit boundary. Only infer that form for an exact payload.
    if (!cin && depth == 8 && !padding && u16(770) == 1 && offset <= b.size() &&
        b.size() - offset == h * ((bytes + 3) & ~Size(3)))
        stride = (bytes + 3) & ~Size(3);
    require(offset <= b.size() && h <= (b.size() - offset) / stride, "Truncated film raster");
    bool transpose = orientation >= 4;
    info = {cin ? "CIN" : "DPX",
            "Uncompressed",
            channels == 1 ? "Grayscale"
            : log         ? "Log RGB"
                          : "RGB",
            transpose ? h : w,
            transpose ? w : h,
            depth,
            channels};
    if (!render)
        return {};
    Grid g(info.width, info.height, edge);
    unsigned maxCode = (1u << depth) - 1;
    Bytes lut(maxCode + 1);
    double black = std::pow(10., (95. - 685.) / 300.);
    for (unsigned i = 0; i <= maxCode; ++i) {
        auto v = double(i) / maxCode;
        lut[i] = log ? srgb(float((std::pow(10., (v * 1023. - 685.) / 300.) - black) / (1. - black)))
                     : unit(float(v));
    }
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
    for (unsigned j = 0; j < g.image.height; ++j)
        for (unsigned i = 0; i < g.image.width; ++i) {
            unsigned x = transpose ? g.y(j) : g.x(i), y = transpose ? g.x(i) : g.y(j);
            if (orientation & (transpose ? 2 : 1))
                x = w - 1 - x;
            if (orientation & (transpose ? 1 : 2))
                y = h - 1 - y;
            auto line = b.subspan(offset + stride * y, bytes);
            auto dst = g.at(i, j);
            unsigned k = channels * x;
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
