#include "layers.hpp"
#include "deflate.hpp"
#include "professional_internal.hpp"
#include "tiff_packbits.hpp"
namespace cpv {
std::size_t photoshop_resources_end(ProfessionalBytes b) {
    using namespace pro;
    require(match(b, "8BPS") && (word(b, 4) == 1 || word(b, 4) == 2));
    Size p = 30 + Size(dword(b, 26));
    return p + 4 + dword(b, p);
}
} // namespace cpv
namespace cpv::pro {
namespace {
struct Resources {
    B jpeg, inks;
    int transparent = -1;
    bool composite = true;
};
Resources resources(B data) {
    Resources result;
    Reader r{data};
    for (unsigned i = 0; !r.data.empty() && i < 4096; ++i) {
        if (!match(r.data, "8BIM"))
            break;
        r.take(4);
        unsigned id = r.u16(), name = r.byte();
        r.take(name + (1 - (name & 1)));
        auto len = r.u32();
        auto value = r.take(len);
        if (len & 1)
            r.take(1);
        if (id == 1036 && len > 28 && dword(value, 0) == 1 && dword(value, 20) == len - 28)
            result.jpeg = value.subspan(28);
        if (id == 1077 && len >= 4 && dword(value, 0) == 1 && (len - 4) % 13 == 0)
            result.inks = value.subspan(4);
        if (id == 1047 && len == 2)
            result.transparent = int(word(value, 0));
        if (id == 1057 && len >= 5 && dword(value, 0) == 1)
            result.composite = value[4] != 0;
    }
    return result;
}
void lab(Byte *p) {
    // Photoshop Lab uses a D50 white point. Convert through D50 XYZ to sRGB.
    float y = (p[2] * 100.f / 255 + 16) / 116;
    auto inverse = [](float f) { return f > 6.f / 29 ? f * f * f : (f - 4.f / 29) * 108.f / 841; };
    float x = .96422f * inverse(y + (int(p[1]) - 128) / 500.f),
          z = .82521f * inverse(y - (int(p[0]) - 128) / 200.f);
    y = inverse(y);
    p[2] = srgb(3.133856f * x - 1.616867f * y - .490615f * z);
    p[1] = srgb(-.978769f * x + 1.916142f * y + .033454f * z);
    p[0] = srgb(.071945f * x - .228991f * y + 1.405243f * z);
}
} // namespace
Image photoshop(B b, ProfessionalInfo &info, bool render, unsigned edge) {
    const auto end = photoshop_resources_end(b);
    bool large = word(b, 4) == 2;
    unsigned channels = word(b, 12), h = dword(b, 14), w = dword(b, 18), depth = word(b, 22),
             mode = word(b, 24);
    unsigned base = mode == 3 || mode == 9 ? 3 : mode == 4 ? 4 : mode == 7 ? channels : 1;
    require(channels >= base && channels <= 56 && w && h && w <= (large ? 300000u : 30000u) &&
                h <= (large ? 300000u : 30000u),
            "Photoshop dimensions or channels");
    require(mode <= 4 || mode == 7 || mode == 8 || mode == 9, "Photoshop color mode");
    require(mode == 0   ? depth == 1
            : mode == 2 ? depth == 8
                        : depth == 8 || depth == 16 || depth == 32,
            "Photoshop sample depth");
    Reader r{b.subspan(26)};
    auto palette = r.take(r.u32());
    if (mode == 2)
        require(palette.size() == 768, "Photoshop palette");
    auto res = resources(r.take(r.u32()));
    info = {large ? "PSB" : "PSD",
            "",
            mode == 4   ? "CMYK"
            : mode == 3 ? "RGB"
            : mode == 2 ? "Indexed"
            : mode == 7 ? "Multichannel"
            : mode == 8 ? "Duotone (gray proof)"
            : mode == 9 ? "Lab"
                        : "Grayscale",
            w,
            h,
            depth,
            channels,
            res.jpeg};
    if (!render && end == b.size() && !res.jpeg.empty())
        return {};
    geometry(w, h);
    auto layerData = r.take(large ? r.u64() : r.u32());
    bool alpha = false;
    if (channels > base && layerData.size() >= (large ? 10 : 6)) {
        Reader layers{layerData};
        auto size = large ? layers.u64() : layers.u32();
        if (size >= 2 && size <= layers.data.size())
            alpha = (layers.u16() & 0x8000) != 0;
    }
    if(!res.composite||r.data.size()<2){
        info.compression="Layer composite";
        if(!render)return {};
        return layers::photoshop_layers(layerData,w,h,depth,mode,large,edge);
    }
    auto merged=[&]() -> Image {
        unsigned compression = r.u16();
        require(compression <= 3, "Photoshop compression");
        info.compression = std::array<Str, 4>{"Uncompressed", "PackBits", "ZIP", "ZIP prediction"}[compression];
        if (!render)
            return {};
        Size row = (Size(w) * depth + 7) / 8;
        Size rows = Size(h) * channels;
        require(row * rows <= 512ull * 1024 * 1024, "Photoshop composite work budget");
        Bytes inflated, unpacked;
        Reader lengths{{}};
        if (compression == 1)
            lengths.data = r.take(rows * (large ? 4 : 2));
        else if (compression >= 2) {
            require(compression != 3 || depth != 1);
            inflated = deflate::inflate_zlib(r.data, row * rows);
            r.data = inflated;
        } else
            require(r.data.size() >= row * rows, "Truncated Photoshop composite");
        Grid g(w, h, edge);
        auto ys = Grid::inverse(h, g.image.height);
        std::vector<unsigned> xs;
        if (w != g.image.width) {
            xs.resize(g.image.width);
            for (unsigned i = 0; i < xs.size(); ++i) xs[i] = g.x(i);
        }
        if (compression == 1) unpacked.reserve(row);
        for (unsigned c = 0; c < channels; ++c) {
            // Spot plates encode paper as white. Resolve the optional DisplayInfo
            // swatch once per channel. Without swatches use a process-color proof.
            Byte ink[3]{};
            if (mode == 7) {
                if (channels >= 3 && c < 3) {
                    std::fill_n(ink, 3, Byte(255));
                    ink[2 - c] = 0;
                }
                if (res.inks.size() >= 13 * (c + 1)) {
                    auto record = res.inks.subspan(13 * c, 13);
                    if (word(record, 0) == 0) {
                        for (unsigned k = 0; k < 3; ++k)
                            ink[2-k] = Byte((word(record, 2 + 2*k) + 128) / 257);
                    } else if (word(record, 0) == 7) {
                        ink[2] = Byte(std::min(255u, (word(record, 2) * 255 + 5000) / 10000));
                        for (unsigned k = 0; k < 2; ++k) {
                            int ab = std::bit_cast<std::int16_t>(std::uint16_t(word(record, 4 + 2*k)));
                            ink[1-k] = Byte(std::clamp(128 + ab / 100, 0, 255));
                        }
                        lab(ink);
                    }
                }
            }
            for (unsigned y = 0; y < h; ++y) {
                auto line = r.take(compression == 1 ? (large ? lengths.u32() : lengths.u16()) : row);
                if (ys[y] < 0 || c >= base + unsigned(alpha))
                    continue;

                if (compression == 1) {
                    decode_packbits_into(line, row, 1, unpacked);
                    line = unpacked;
                }
                if (compression == 3) {
                    auto dst = inflated.data() + row * (Size(c) * h + y);
                    if (depth == 16) {
                        unsigned sum = 0;
                        for (unsigned x = 0; x < w; ++x) {
                            sum += word(line, 2 * x);
                            dst[2 * x] = Byte(sum >> 8);
                            dst[2 * x + 1] = Byte(sum);
                        }
                    } else
                        for (Size i = 1; i < row; ++i)
                            dst[i] += dst[i - 1];
                }
                // Hoist channel dispatch and axis mapping out of the common RGB8 loop.
                if (mode == 3 && depth == 8) {
                    auto dst = g.at(0, ys[y]);
                    unsigned channel = c == 3 ? 3 : 2 - c;
                    for (unsigned i = 0; i < g.image.width; ++i, dst += 4) {
                        dst[channel] = line[xs.empty() ? i : xs[i]];
                        if (!c && !alpha) dst[3] = 255;
                    }
                    continue;
                }
                for (unsigned i = 0; i < g.image.width; ++i) {
                    auto x = xs.empty() ? i : xs[i];
                    auto p = g.at(i, ys[y]);
                    if (!c)
                        p[3] = 255;
                    Byte value;
                    if (depth == 1)
                        value = (line[x / 8] & (128 >> (x % 8))) ? 0 : 255;
                    else if (depth == 8)
                        value = line[x];
                    else if (depth == 16)
                        value = Byte((word(line, 2 * x) + 128) / 257);
                    else {
                        unsigned raw = 0;
                        if (compression == 3)
                            for (unsigned k = 0; k < 4; ++k)
                                raw = (raw << 8) | line[k * w + x];
                        else
                            raw = dword(line, 4 * x);
                        float sample = std::bit_cast<float>(raw);
                        value = c == base ? unit(sample) : srgb(sample);
                    }
                    if (mode == 7) {
                        for (unsigned k = 0; k < 3; ++k) {
                            auto transmittance = value + layers::mul(255 - value, ink[k]);
                            p[k] = Byte(layers::mul(c ? p[k] : 255, transmittance));
                        }
                    } else if (c == base)
                        p[3] = value;
                    else if (mode == 2) {
                        for (unsigned k = 0; k < 3; ++k)
                            p[2 - k] = palette[k * 256 + value];
                        if (value == res.transparent)
                            p[3] = 0;
                    } else if (base == 1)
                        p[0] = p[1] = p[2] = value;
                    else if (c == 3) {
                        for (unsigned k = 0; k < 3; ++k)
                            p[k] = Byte((unsigned(p[k]) * value + 127) / 255);
                    } else
                        p[2 - c] = value;
                    if (mode == 9 && c == 2)
                        lab(p);
                }
            }
        }
        // The merged RGB data with a negative layer count is matted on white.
        if (alpha && mode == 3 && depth != 32) {
            for (Size i = 0; i < g.image.pixels.size(); i += 4) {
                auto p = g.image.pixels.data() + i;
                if (p[3] && p[3] != 255)
                    for (unsigned k = 0; k < 3; ++k)
                        p[k] = Byte(std::max(0, 255 - (255 - p[k]) * 255 / p[3]));
            }
        }
        return std::move(g.image);
    };
    try{return merged();}
    catch(const std::runtime_error& original){
        // Some editors write a valid layer section but omit or truncate
        // the compatibility image. Never accept an empty layer stack.
        if(!render || layerData.empty())throw;
        try{
            auto result=layers::photoshop_layers(layerData,w,h,depth,mode,large,edge);
            info.compression="Layer composite";
            return result;
        }catch(const std::runtime_error&){throw original;}
    }
}
} // namespace cpv::pro
