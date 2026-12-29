#include "deflate.hpp"
#include "layers.hpp"
#include <map>
namespace cpv::layers {
namespace {
// Hue in CIE LCh(ab), referenced to the D50 white point.
void lch_hue(Byte *d, const Byte *s, unsigned a) {
    auto lab = [](const Byte *p) {
        auto linear = [](Byte c) {
            double v = c / 255.;
            return v <= .04045 ? v / 12.92 : std::pow((v + .055) / 1.055, 2.4);
        };
        double r = linear(p[2]), g = linear(p[1]), b = linear(p[0]);
        auto f = [](double v) { return v > 216. / 24389 ? std::cbrt(v) : v * 841 / 108 + 4. / 29; };
        double x = f((.4360747 * r + .3850649 * g + .1430804 * b) / .96422);
        double y = f(.2225045 * r + .7168786 * g + .0606169 * b);
        double z = f((.0139322 * r + .0971045 * g + .7141733 * b) / .82521);
        return std::array<double, 3>{y, 500 * (x - y), 200 * (y - z)};
    };
    auto dst = lab(d), src = lab(s);
    double chroma = std::hypot(src[1], src[2]);
    if (chroma < .0001)
        return;
    double ratio = std::hypot(dst[1], dst[2]) / chroma;
    auto f = [](double v) { return v > 6. / 29 ? v * v * v : (v - 4. / 29) * 108 / 841; };
    double x = .96422 * f(dst[0] + ratio * src[1] / 500), y = f(dst[0]),
           z = .82521 * f(dst[0] - ratio * src[2] / 200);
    Byte result[]{pro::srgb(float(.071945 * x - .228991 * y + 1.405243 * z)),
                  pro::srgb(float(-.978769 * x + 1.916142 * y + .033454 * z)),
                  pro::srgb(float(3.133856 * x - 1.616867 * y - .490615 * z))};
    for (unsigned k = 0; k < 3; ++k)
        d[k] = Byte((a * result[k] + (255 - a) * d[k] + 127) / 255);
}
void mix(Byte *d, const Byte *s, unsigned alpha, Blend m, unsigned x, unsigned y) {
    unsigned a = mul(s[3], alpha);
    if (!a)
        return;
    switch (m) {
    case Blend::erase:
        d[3] = Byte(mul(d[3], 255 - a));
        return;
    case Blend::split:
        d[3] = Byte(d[3] > a ? d[3] - a : 0);
        return;
    case Blend::dissolve: {
        unsigned seed = x * 0x9e3779b9u + y * 0x85ebca6bu;
        seed = (seed ^ (seed >> 16)) * 0x7feb352du;
        if (((seed ^ (seed >> 15)) % 255) < a) {
            std::copy_n(s, 3, d);
            d[3] = 255;
        }
        return;
    }
    case Blend::lchHue:
        lch_hue(d, s, a);
        return;
    case Blend::colorErase: {
        double left = 0;
        for (unsigned k = 0; k < 3; ++k) {
            if (d[k] > s[k])
                left = std::max(left, double(d[k] - s[k]) / (255 - s[k]));
            if (d[k] < s[k])
                left = std::max(left, double(s[k] - d[k]) / s[k]);
        }
        double remove = (1 - left) * a / 255;
        if (remove < 1)
            for (unsigned k = 0; k < 3; ++k)
                d[k] = Byte(std::clamp((d[k] - s[k] * remove) / (1 - remove) + .5, 0., 255.));
        d[3] = Byte(d[3] * (1 - remove) + .5);
        return;
    }
    default:
        pixel(d, s, alpha, m);
    }
}
struct Header {
    B b, palette;
    unsigned version{}, w{}, h{}, model{}, compression{}, precision = 150;
    Size list{};
    Size pointer(Reader &r) const { return version >= 11 ? r.u64() : r.u32(); }
    Reader at(Size p) const {
        require(p && p < b.size());
        return {b.subspan(p)};
    }
    template <class F> void props(Reader &r, F read) const {
        for (unsigned i = 0; i < 4096; ++i) {
            auto id = r.u32();
            auto value = r.take(r.u32());
            if (!id)
                return;
            read(id, value);
        }
        fail("XCF property limit");
    }
    explicit Header(B data) : b(data) {
        Reader r{b};
        auto magic = r.take(14);
        require(!magic[13]);
        if (magic[9] == 'v') {
            for (auto x : magic.subspan(10, 3)) {
                require(x >= '0' && x <= '9');
                version = version * 10 + x - '0';
            }
        } else
            require(match(magic.subspan(9), "file"));
        require(version <= 25);
        w = r.u32();
        h = r.u32();
        model = r.u32();
        geometry(w, h);
        require(model <= 2);
        if (version >= 4)
            precision = r.u32();
        if (version == 4) {
            require(precision < 5);
            precision = std::array<unsigned, 5>{150, 250, 300, 500, 600}[precision];
        }
        props(r, [&](unsigned id, B value) {
            if (id == 17) {
                require(value.size() == 1);
                compression = value[0];
            }
            if (id == 1) {
                unsigned n = dword(value, 0);
                require(n <= 256);
                palette = part(value, 4, 3 * n);
            }
        });
        require(compression <= 2);
        list = b.size() - r.data.size();
    }
    Bytes tile(Size pos, unsigned area, unsigned bytes) const {
        auto r = at(pos);
        Size size = Size(area) * bytes;
        if (!compression) {
            auto data = r.take(size);
            return Bytes(data.begin(), data.end());
        }
        if (compression == 2)
            return deflate::inflate_zlib_member(r.data.first(std::min(r.data.size(), size * 2 + 1024)), size);
        Bytes out(size);
        // The byte planes are separate only inside an RLE tile.
        for (unsigned c = 0; c < bytes; ++c) {
            for (unsigned i = 0; i < area;) {
                auto op = r.byte(), n = op < 128 ? op + 1 : 256 - op;
                if (n == 128)
                    n = r.u16();
                require(n && n <= area - i);
                if (op < 128) {
                    Byte v = Byte(r.byte());
                    for (unsigned j = 0; j < n; ++j)
                        out[Size(i++) * bytes + c] = v;
                } else
                    for (auto v : r.take(n))
                        out[Size(i++) * bytes + c] = v;
            }
        }
        return out;
    }
    double native_sample(B data) const {
        double v;
        switch (precision / 100) {
        case 1:
            v = data[0] / 255.;
            break;
        case 2:
            v = word(data, 0) / 65535.;
            break;
        case 3:
            v = dword(data, 0) / 4294967295.;
            break;
        case 5: {
            auto n = word(data, 0);
            auto e = (n >> 10) & 31;
            v = std::ldexp(double((n & 1023) + (e ? 1024 : 0)), int(e ? e : 1) - 25);
            if (n & 32768)
                v = -v;
            break;
        }
        case 6:
            v = std::bit_cast<float>(dword(data, 0));
            break;
        case 7: {
            Reader r{data};
            v = std::bit_cast<double>(r.u64());
            break;
        }
        default:
            fail("XCF precision");
        }
        return !(v>0) ? 0 : std::min(v,1.);
    }
    Byte sample(B data, bool color) const {
        if(precision==150)return data[0];
        auto v=native_sample(data);
        return color && precision % 100 == 0 ? srgb(float(v)) : unit(float(v));
    }
    void raster(Size pos, unsigned width, unsigned height, unsigned type, Canvas &dst, int x, int y,
                unsigned alpha, Blend m, B mask, bool maskOnly = false) const {
        auto r = at(pos);
        require(r.u32() == width && r.u32() == height);
        unsigned bytes = r.u32(), channels = (type < 2 ? 3u : 1u) + (type & 1);
        require(type < 6 && bytes && bytes <= 32 && bytes % channels == 0);
        unsigned step = bytes / channels;
        auto p = precision / 100;
        require(step == (p == 1 ? 1 : p == 2 || p == 5 ? 2 : p == 7 ? 8 : 4));
        auto level = at(pointer(r));
        require(level.u32() == width && level.u32() == height);
        for (unsigned ty = 0; ty < height; ty += 64)
            for (unsigned tx = 0; tx < width; tx += 64) {
                auto offset = pointer(level);
                unsigned tw = std::min(64u, width - tx), th = std::min(64u, height - ty);
                if (!offset)
                    continue;
                int left = x + int(tx), top = y + int(ty);
                if (left >= int(dst.width) || top >= int(dst.height) || left + int(tw) <= 0 ||
                    top + int(th) <= 0)
                    continue;
                Bytes unpacked;
                dst.visit(left, top, tw, th, [&](Byte *d, unsigned u, unsigned v) {
                    if (unpacked.empty())
                        unpacked = tile(offset, tw * th, bytes);
                    B src = B(unpacked).subspan((v * tw + u) * bytes, bytes);
                    if (maskOnly) {
                        d[3] = sample(src, false);
                        return;
                    }
                    Byte s[]{0, 0, 0, 255};
                    if (type < 2) {
                        for (unsigned i = 0; i < 3; ++i)
                            s[2 - i] = sample(src.subspan(i * step), true);
                    } else if (type < 4)
                        s[0] = s[1] = s[2] = sample(src, true);
                    else {
                        auto rgb = part(palette, 3 * src[0], 3);
                        for (unsigned i = 0; i < 3; ++i)
                            s[2 - i] = rgb[i];
                    }
                    if (type & 1)
                        s[3] = sample(src.last(step), false);
                    if (!mask.empty())
                        s[3] = Byte(mul(s[3], mask[d - dst.image.pixels.data() + 3]));
                    if(m>=Blend::erase && m<=Blend::dissolve){
                        mix(d,s,alpha,m,tx+u,ty+v);
                        dst.reset_pixel(d);
                    }else if(p>=2 && precision%100!=0 && type<4){
                        // Retain fractional channels until after alpha/mask composition.
                        double precise[4];
                        for(unsigned k=0;k<3;++k)
                            precise[k]=255.*native_sample(src.subspan(type<2?(2-k)*step:0));
                        precise[3]=(type&1)?255.*native_sample(src.last(step)):255.;
                        if(!mask.empty())precise[3]*=mask[d-dst.image.pixels.data()+3]/255.;
                        dst.paint(d,s,alpha,m,precise);
                    }else dst.paint(d,s,alpha,m);
                });
            }
    }
    Image render(unsigned edge) const {
        struct Layer {
            unsigned width, height, type, opacity = 255, mode = 0;
            int x{}, y{};
            bool group{}, visible = true, apply = true;
            Size data{}, mask{};
            unsigned depth{};
        };
        std::vector<Layer> records;
        auto index = at(list);
        Budget budget;
        for (;;) {
            auto offset = pointer(index);
            if (!offset)
                break;
            require(records.size() < 2048);
            auto r = at(offset);
            Layer l{r.u32(), r.u32(), r.u32()};
            geometry(l.width, l.height);
            r.take(r.u32());
            props(r, [&](unsigned id, B a) {
                switch (id) {
                case 6:
                    l.opacity = dword(a, 0);
                    require(l.opacity <= 255);
                    break;
                case 7:
                    l.mode = dword(a, 0);
                    break;
                case 8:
                    l.visible = dword(a, 0) != 0;
                    break;
                case 11:
                    l.apply = dword(a, 0) != 0;
                    break;
                case 15:
                    l.x = coord(dword(a, 0));
                    l.y = coord(dword(a, 4));
                    break;
                case 29:
                    l.group = true;
                    break;
                case 30:
                    require(a.size() <= 128);
                    l.depth = unsigned(a.size() / 4);
                    break;
                }
            });
            l.data = pointer(r);
            l.mask = pointer(r);
            records.push_back(l);
        }
        require(!records.empty());
        // XCF stores parent groups before their children, topmost first.
        std::vector<unsigned> ancestors{255};
        for (auto &l : records) {
            if (l.depth)
                require(l.depth <= ancestors.size());
            auto depth = l.depth ? l.depth - 1 : 0;
            ancestors.resize(depth + 1);
            l.opacity = l.visible ? mul(l.opacity, ancestors.back()) : 0;
            if (l.group)
                ancestors.push_back(l.opacity);
        }
        Canvas dst(w, h, edge);
        for (auto it = records.rbegin(); it != records.rend(); ++it) {
            auto l = *it;
            if (!l.opacity || l.group)
                continue;
            budget.use(l.width, l.height);
            Blend mode = Blend::normal;
            switch (l.mode) {
            case 0:
            case 28:
                break;
            case 1:
                mode = Blend::dissolve;
                break;
            case 24:
                mode = Blend::lchHue;
                break;
            case 57:
                mode = Blend::colorErase;
                break;
            case 58:
                mode = Blend::erase;
                break;
            case 60:
                mode = Blend::split;
                break;
            case 3:
            case 30:
                mode = Blend::multiply;
                break;
            case 4:
            case 31:
                mode = Blend::screen;
                break;
            case 5:
            case 19:
                mode = Blend::soft;
                break;
            case 23:
                mode = Blend::overlay;
                break;
            case 6:
            case 32:
                mode = Blend::difference;
                break;
            case 7:
            case 33:
                mode = Blend::add;
                break;
            case 8:
            case 34:
                mode = Blend::subtract;
                break;
            case 9:
            case 35:
                mode = Blend::darken;
                break;
            case 10:
            case 36:
                mode = Blend::lighten;
                break;
            case 15:
            case 41:
                mode = Blend::divide;
                break;
            case 16:
            case 42:
                mode = Blend::dodge;
                break;
            case 17:
            case 43:
                mode = Blend::burn;
                break;
            case 18:
            case 44:
                mode = Blend::hard;
                break;
            case 45:
                mode = Blend::soft;
                break;
            case 20: case 46: mode=Blend::grainExtract; break;
            case 21: case 47: mode=Blend::grainMerge; break;
            case 48: mode = Blend::vividLight; break;
            case 49: mode = Blend::pinLight; break;
            case 50: mode = Blend::linearLight; break;
            case 51: mode = Blend::hardMix; break;
            case 53: mode = Blend::linearBurn; break;
            case 52:
                mode = Blend::exclusion;
                break;
            case 11:
            case 37:
                mode = Blend::hue;
                break;
            case 12:
            case 38:
                mode = Blend::saturation;
                break;
            case 13:
            case 39:
                mode = Blend::color;
                break;
            case 14:
            case 40:
            case 56:
                mode = Blend::luminosity;
                break;
            default:
                fail("Unsupported XCF blend");
            }
            std::optional<Canvas> mask;
            if (l.mask && l.apply) {
                auto r = at(l.mask);
                auto mw = r.u32(), mh = r.u32();
                require(mw == l.width && mh == l.height);
                r.take(r.u32());
                props(r, [](unsigned, B) {});
                budget.use(w, h);
                mask.emplace(w, h, edge);
                raster(pointer(r), mw, mh, 2, *mask, l.x, l.y, 255, mode, {}, true);
            }
            raster(l.data, l.width, l.height, l.type, dst, l.x, l.y, l.opacity, mode,
                   mask ? B(mask->image.pixels) : B{});
        }
        return std::move(dst.image);
    }
};
} // namespace
Scene xcf(B b) {
    Header h(b);
    Scene s{{"XCF", h.w, h.h}};
    s.draw = [h](unsigned, unsigned edge) { return h.render(edge); };
    return s;
}
} // namespace cpv::layers
