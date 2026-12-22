// TinyVG 1. Compile drawing commands once. Use the same page renderer
// for the first view, Explorer and zoomed regions.
struct TinyVG {
    B bytes;
    unsigned widthBytes = 2, divisor = 1, steps = 0, serial = 0;
    using Str = std::string;
    std::vector<Str> palette;
    Str xml;
    unsigned get(unsigned n = 1) {
        auto v = le(bytes, 0, n);
        bytes = bytes.subspan(n);
        return v;
    }
    unsigned var() {
        unsigned value = 0;
        for (unsigned shift = 0; shift <= 28; shift += 7) {
            unsigned u = get();
            require(shift < 28 || u < 16);
            value |= (u & 127) << shift;
            if (u < 128)
                return value;
        }
        throw std::runtime_error("TinyVG integer");
    }
    unsigned count() {
        auto v = var();
        require(v < 200000);
        return v + 1;
    }
    unsigned dimension() {
        auto v = get(widthBytes);
        if (v)
            return v;
        require(widthBytes < 4);
        return 1u << (8 * widthBytes);
    }
    double unit() {
        unsigned v = get(widthBytes);
        auto signedValue = int64_t(v);
        if (v & (1u << (8 * widthBytes - 1)))
            signedValue -= int64_t(1) << (8 * widthBytes);
        return double(signedValue) / divisor;
    }
    static Str num(double v) {
        char b[48];
        auto r = std::to_chars(b, b + 48, v);
        require(r.ec == std::errc{});
        return {b, r.ptr};
    }
    Str point() {
        auto x = num(unit());
        return x + " " + num(unit()) + " ";
    }
    const Str &color() {
        auto i = var();
        require(i < palette.size());
        return palette[i];
    }
    Str paint(unsigned k) {
        if (!k)
            return color();
        require(k <= 2 && ++serial <= 4096);
        auto x = unit(), y = unit(), u = unit(), v = unit();
        auto &first = color();
        auto &last = color();
        auto radius = std::hypot(x - u, y - v);
        if (!radius)
            return last;
        Str id = "t" + std::to_string(serial), tag = k == 1 ? "linearGradient" : "radialGradient";
        xml += "<" + tag + " id='" + id + "' gradientUnits='userSpaceOnUse' ";
        if (k == 1)
            xml += "x1='" + num(x) + "' y1='" + num(y) + "' x2='" + num(u) + "' y2='" + num(v) + "'";
        else
            xml += "cx='" + num(x) + "' cy='" + num(y) + "' r='" + num(radius) + "'";
        xml += "><stop offset='0' stop-color='" + first + "'/><stop offset='1' stop-color='" + last + "'/></" +
               tag + ">";
        return "url(#" + id + ")";
    }
    void tick() { require(++steps <= 250000 && xml.size() < 8 * 1024 * 1024); }
    Str paths(unsigned n, const Str &pen, double width, Str &strokes) {
        std::vector<unsigned> sizes(n);
        for (auto &s : sizes)
            s = count();
        Str d;
        for (auto size : sizes) {
            auto x = num(unit()), y = num(unit());
            auto startX = x, startY = y;
            auto pos = [&] { return x + " " + y + " "; };
            auto endPoint = [&] {
                x = num(unit());
                y = num(unit());
                return pos();
            };
            d += "M" + pos();
            size_t begin = d.size();
            Str origin = pos();
            double thickness = width;
            auto flush = [&] {
                if (!pen.empty() && begin < d.size()) {
                    strokes +=
                        "<path fill='none' stroke='" + pen + "' stroke-width='" + num(thickness ? thickness : 1) +
                        "' stroke-linejoin='round' stroke-linecap='round' d='M" + origin + d.substr(begin) + "'/>";
                    require(strokes.size() <= 8 * 1024 * 1024);
                }
                begin = d.size();
                origin = pos();
            };
            for (unsigned i = 0; i < size; ++i) {
                tick();
                unsigned tag = get();
                require(!(tag & 0x78));
                if (tag & 128) {
                    flush();
                    thickness = unit();
                    require(thickness >= 0);
                }
                switch (tag & 7) {
                case 0:
                    d += "L" + endPoint();
                    break;
                case 1:
                    x = num(unit());
                    d += "H" + x + " ";
                    break;
                case 2:
                    y = num(unit());
                    d += "V" + y + " ";
                    break;
                case 3:
                case 7:
                    if ((tag & 7) == 3)
                        d += "C" + point();
                    else
                        d += "Q";
                    d += point();
                    d += endPoint();
                    break;
                case 4:
                case 5: {
                    unsigned f = get();
                    require(f < 4);
                    auto rx = num(unit()), ry = tag & 1 ? num(unit()) : rx, a = tag & 1 ? num(unit()) : "0";
                    d += "A" + rx + " " + ry + " " + a + (f & 1 ? " 1" : " 0") + (f & 2 ? " 0 " : " 1 ") +
                         endPoint();
                    break;
                }
                case 6:
                    x = startX;
                    y = startY;
                    d += "L" + pos();
                    break;
                }
            }
            flush();
        }
        return d;
    }
    Scene parse() {
        require(get(3) == 0x15672);
        auto config = get();
        divisor = 1u << (config & 15);
        unsigned range = config >> 6, encoding = (config >> 4) & 3;
        require(range < 3 && encoding < 3);
        widthBytes = range == 0 ? 2 : range == 1 ? 1 : 4;
        auto w = dimension(), h = dimension();
        dimensions(w, h);
        auto colors = var();
        require(colors <= 65536);
        for (unsigned i = 0; i < colors; i++) {
            Str hex = "#";
            auto append = [&](unsigned v) {
                constexpr auto digits = "0123456789abcdef";
                hex += digits[v >> 4];
                hex += digits[v & 15];
            };
            if (encoding == 1) {
                auto bits = get(2);
                append(((bits & 31) * 255 + 15) / 31);
                append((((bits >> 5) & 63) * 255 + 31) / 63);
                append(((bits >> 11) * 255 + 15) / 31);
            } else
                for (unsigned k = 0; k < 4; k++) {
                    if (!encoding)
                        append(get());
                    else {
                        float v = std::bit_cast<float>(get(4));
                        require(std::isfinite(v));
                        append(unsigned(std::clamp(v, 0.f, 1.f) * 255 + .5f));
                    }
                }
            palette.push_back(hex);
        }
        xml = "<svg width='" + num(w) + "' height='" + num(h) + "' viewBox='0 0 " + num(w) + " " + num(h) + "'>";
        for (;;) {
            tick();
            auto tag = get(), op = tag & 63;
            if (!op)
                break;
            require(op <= 10);
            bool outline = op >= 8, stroke = op >= 4, fill = op <= 3 || outline;
            unsigned packed = outline ? get() : 0, n = outline ? 1 + (packed & 63) : count();
            auto primary = paint(tag >> 6);
            Str style = " fill='" + (fill ? primary : "none") + "' fill-rule='evenodd'";
            Str pen;
            double width = 0;
            auto fillStyle = style;
            if (stroke) {
                pen = outline ? paint(packed >> 6) : primary;
                width = unit();
                require(width >= 0);
                style += " stroke='" + pen + "' stroke-width='" + num(width ? width : 1) +
                         "' stroke-linejoin='round' stroke-linecap='round'";
            }
            if (op == 2 || op == 9) {
                for (unsigned i = 0; i < n; ++i) {
                    tick();
                    auto x = num(unit()), y = num(unit()), rw = num(unit()), rh = num(unit());
                    xml +=
                        "<rect x='" + x + "' y='" + y + "' width='" + rw + "' height='" + rh + "'" + style + "/>";
                }
            } else {
                Str d;
                if (op == 3 || op == 7 || op == 10) {
                    Str strokes;
                    d = paths(n, pen, width, strokes);
                    if (fill)
                        xml += "<path d='" + d + "'" + fillStyle + "/>";
                    xml += strokes;
                    continue;
                } else {
                    for (unsigned i = 0; i < n; ++i) {
                        tick();
                        d += (i == 0 || op == 4 ? "M" : "L") + point();
                        if (op == 4)
                            d += "L" + point();
                    }
                    if (op == 1 || op == 5 || op == 8)
                        d += "Z";
                }
                xml += "<path d='" + d + "'" + style + "/>";
            }
        }
        xml += "</svg>";
        return vector_page("TinyVG", w, h, std::move(xml));
    }
};
