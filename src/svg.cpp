#include "svg.hpp"
#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <numbers>
#include <stdexcept>
#include <string>
#include <utility>

namespace cpv {
namespace {
using S = std::string_view;
using Byte = std::uint8_t;
constexpr double pi = std::numbers::pi;
constexpr S space = " \r\n\t";
void need(bool ok) {
    if (!ok)
        throw std::runtime_error("Unsupported or invalid static SVG");
}
void trim(S &s, S chars = space) { s.remove_prefix(std::min(s.size(), s.find_first_not_of(chars))); }
S clean(S s) {
    trim(s);
    s = s.substr(0, s.find_last_not_of(space) + 1);
    return s;
}
bool take(S &s, S token) {
    if (!s.starts_with(token))
        return false;
    s.remove_prefix(token.size());
    return true;
}
S until(S &s, S delimiter) {
    auto pos = s.find(delimiter);
    need(pos != S::npos);
    auto result = s.substr(0, pos);
    s.remove_prefix(pos + delimiter.size());
    return result;
}
double number(S &s) {
    trim(s, " ,\r\n\t");
    take(s, "+");
    double v = 0;
    auto [end, err] = std::from_chars(s.data(), s.data() + s.size(), v);
    need(err == std::errc{} && std::isfinite(v) && std::abs(v) <= 1e7);
    s.remove_prefix(end - s.data());
    trim(s, " ,\r\n\t");
    return v;
}
double length(S s, double fallback = 0) {
    if (s.empty())
        return fallback;
    double v = number(s);
    if (s == "pt")
        return v * 96 / 72;
    if (s == "mm")
        return v * 96 / 25.4;
    if (s == "cm")
        return v * 96 / 2.54;
    if (s == "in")
        return v * 96;
    need(s.empty() || s == "px");
    return v;
}
struct Attributes {
    std::vector<std::pair<S, S>> entries;
    S get(S name, S def = {}) const {
        for (auto i = entries.rbegin(); i != entries.rend(); ++i)
            if (i->first == name)
                return i->second;
        return def;
    }
    double value(S name, double def = 0) const { return length(get(name), def); }
    void add(S name, S value) {
        need(entries.size() < 96 && !name.empty() && !name.starts_with("on") && name != "href" &&
             name != "xlink:href");
        entries.emplace_back(name, clean(value));
    }
    void style() {
        auto s = get("style");
        while (!s.empty()) {
            auto field = clean(s.substr(0, s.find(';')));
            s.remove_prefix(std::min(s.size(), s.find(';')));
            take(s, ";");
            if (!field.empty()) {
                auto key = clean(until(field, ":"));
                add(key, field);
            }
        }
    }
};
struct Point {
    double x{}, y{};
    Point operator+(Point q) const { return {x + q.x, y + q.y}; }
    Point operator-(Point q) const { return {x - q.x, y - q.y}; }
    Point operator*(double k) const { return {x * k, y * k}; }
    double norm() const { return std::hypot(x, y); }
};
struct Matrix {
    double a = 1, b{}, c{}, d = 1, e{}, f{};
    Point operator()(Point p) const {
        Point q{a * p.x + c * p.y + e, b * p.x + d * p.y + f};
        need(std::abs(q.x) <= 1e9 && std::abs(q.y) <= 1e9);
        return q;
    }
    void append(Matrix m) {
        *this = {a * m.a + c * m.b, b * m.a + d * m.b,     a * m.c + c * m.d,
                 b * m.c + d * m.d, a * m.e + c * m.f + e, b * m.e + d * m.f + f};
        for (double v : {a, b, c, d, e, f})
            need(std::abs(v) <= 1e9);
    }
    void transform(S s) {
        trim(s);
        while (!s.empty()) {
            auto cmd = clean(until(s, "("));
            auto args = until(s, ")");
            double x = number(args);
            if (cmd == "translate")
                append({1, 0, 0, 1, x, args.empty() ? 0 : number(args)});
            else if (cmd == "scale")
                append({x, 0, 0, args.empty() ? x : number(args)});
            else if (cmd == "matrix")
                append({x, number(args), number(args), number(args), number(args), number(args)});
            else if (cmd == "rotate") {
                double angle = x * pi / 180, u = 0, v = 0;
                if (!args.empty()) {
                    u = number(args);
                    v = number(args);
                }
                append({1, 0, 0, 1, u, v});
                append({std::cos(angle), std::sin(angle), -std::sin(angle), std::cos(angle)});
                append({1, 0, 0, 1, -u, -v});
            } else
                need(false);
            need(args.empty());
            trim(s, " ,\n\t\r");
        }
    }
};
using Color = std::array<unsigned, 4>;
Color color(S s) {
    if (s == "none" || s == "transparent")
        return {};
    unsigned rgb = 0, alpha = 255;
    if (take(s, "#")) {
        need(s.size() == 3 || s.size() == 4 || s.size() == 6 || s.size() == 8);
        auto [end, err] = std::from_chars(s.data(), s.data() + s.size(), rgb, 16);
        need(err == std::errc{} && end == s.data() + s.size());
        if (s.size() <= 4) {
            unsigned full = 0;
            for (unsigned i = 0; i < s.size(); ++i)
                full |= 17 * ((rgb >> (4 * i)) & 15) << (8 * i);
            rgb = full;
        }
        if (s.size() == 4 || s.size() == 8) {
            alpha = rgb & 255;
            rgb >>= 8;
        }
    } else if (take(s, "rgb(")) {
        for (int i = 0; i < 3; i++) {
            double v = number(s);
            need(v >= 0 && v <= 255);
            rgb = rgb * 256 + unsigned(v + .5);
        }
        need(s == ")");
    } else {
        constexpr std::pair<S, unsigned> names[] = {
            {"black", 0},          {"white", 0xffffff},  {"red", 0xff0000},    {"blue", 255},
            {"green", 0x008000},   {"lime", 0x00ff00},   {"cyan", 0xffff},     {"aqua", 0xffff},
            {"magenta", 0xff00ff}, {"yellow", 0xffff00}, {"gray", 0x808080},   {"grey", 0x808080},
            {"purple", 0x800080},  {"orange", 0xffa500}, {"silver", 0xc0c0c0}, {"navy", 128},
            {"teal", 0x8080},      {"maroon", 0x800000}, {"olive", 0x808000},  {"fuchsia", 0xff00ff}};
        auto it = std::find_if(std::begin(names), std::end(names), [&](auto pair) { return pair.first == s; });
        need(it != std::end(names));
        rgb = it->second;
    }
    return {rgb & 255, (rgb >> 8) & 255, rgb >> 16, alpha};
}
struct Style {
    Matrix matrix;
    Color fill{0, 0, 0, 255}, stroke{}, ink{0, 0, 0, 255};
    double width = 1, opacity = 1, fill_alpha = 1, stroke_alpha = 1;
    bool even = false, hidden = false;
    void set(const Attributes &a) {
        matrix.transform(a.get("transform"));
        if (auto c = a.get("color"); !c.empty())
            ink = color(c);
        auto paint = [&](S name, Color &target) {
            auto v = a.get(name);
            if (!v.empty() && v != "inherit")
                target = v == "currentColor" ? ink : color(v);
        };
        paint("fill", fill);
        paint("stroke", stroke);
        width = a.value("stroke-width", width);
        need(width >= 0);
        opacity *= std::clamp(a.value("opacity", 1), 0., 1.);
        fill_alpha = std::clamp(a.value("fill-opacity", fill_alpha), 0., 1.);
        stroke_alpha = std::clamp(a.value("stroke-opacity", stroke_alpha), 0., 1.);
        even = a.get("fill-rule", even ? "evenodd" : "nonzero") == "evenodd";
        hidden |= a.get("display") == "none" || a.get("visibility") == "hidden";
        for (auto key : {"clip-path", "mask", "filter", "stroke-dasharray"})
            need(a.get(key, "none") == "none");
    }
};
using Line = std::vector<Point>;
using Paths = std::vector<Line>;
struct Geometry {
    Matrix matrix;
    Paths paths;
    unsigned &budget;
    void move(Point p) {
        paths.emplace_back();
        line(p);
    }
    void line(Point p) {
        need(budget && !paths.empty());
        --budget;
        paths.back().push_back(matrix(p));
    }
    void close() {
        need(!paths.empty() && budget);
        --budget;
        paths.back().push_back(paths.back().front());
    }
    unsigned steps(double n) const { return unsigned(std::clamp(std::ceil(n), 4., 1024.)); }
    void curve(Point p, Point u, Point v, Point q) {
        unsigned n = steps(2 * std::sqrt((matrix(p) - matrix(u)).norm() + (matrix(u) - matrix(v)).norm() +
                                         (matrix(v) - matrix(q)).norm()));
        for (unsigned i = 1; i <= n; ++i) {
            double t = double(i) / n, s = 1 - t;
            line(p * (s * s * s) + u * (3 * s * s * t) + v * (3 * t * t * s) + q * (t * t * t));
        }
    }
    void arc(Point p, double rx, double ry, double angle, bool large, bool sweep, Point q) {
        if (rx == 0 || ry == 0 || (p - q).norm() < 1e-10) {
            line(q);
            return;
        }
        rx = std::abs(rx);
        ry = std::abs(ry);
        need(rx >= 1e-8 && ry >= 1e-8);
        double c = std::cos(angle), s = std::sin(angle);
        auto d = (p - q) * .5;
        double x = (c * d.x + s * d.y) / rx, y = (c * d.y - s * d.x) / ry;
        double size = std::hypot(x, y);
        if (size > 1) {
            rx *= size;
            ry *= size;
            x /= size;
            y /= size;
            size = 1;
        }
        double k = (large == sweep ? -1 : 1) * std::sqrt(std::max(0., 1 - size * size)) / size;
        Point center{y * k, -x * k};
        auto offset = [&](Point v) { return Point{c * v.x * rx - s * v.y * ry, s * v.x * rx + c * v.y * ry}; };
        auto origin = (p + q) * .5 + offset(center);
        double start = std::atan2(y - center.y, x - center.x);
        double span = std::atan2(-y - center.y, -x - center.x) - start;
        if (sweep && span < 0)
            span += 2 * pi;
        if (!sweep && span > 0)
            span -= 2 * pi;
        double radius = std::max(rx, ry) * (std::hypot(matrix.a, matrix.b) + std::hypot(matrix.c, matrix.d));
        auto n = steps(std::abs(span) * std::sqrt(radius));
        for (unsigned i = 1; i < n; ++i) {
            double t = start + span * i / n;
            line(origin + offset({std::cos(t), std::sin(t)}));
        }
        line(q);
    }
    void path(S s) {
        Point p{}, start{}, control{};
        char cmd = 0, last = 0;
        trim(s);
        while (!s.empty()) {
            char next = s.front();
            if ((next >= 'a' && next <= 'z') || (next >= 'A' && next <= 'Z')) {
                cmd = next;
                s.remove_prefix(1);
            }
            bool relative = cmd >= 'a';
            char op = relative ? char(cmd - 32) : cmd;
            auto point = [&]() { return Point{number(s), number(s)} + (relative ? p : Point{}); };
            if (op == 'M') {
                start = p = point();
                move(p);
                cmd = relative ? 'l' : 'L';
            } else if (op == 'Z') {
                close();
                p = start;
                cmd = 0;
            } else if (op == 'L') {
                p = point();
                line(p);
            } else if (op == 'H') {
                p.x = number(s) + (relative ? p.x : 0);
                line(p);
            } else if (op == 'V') {
                p.y = number(s) + (relative ? p.y : 0);
                line(p);
            } else if (op == 'C' || op == 'S') {
                auto a = op == 'C' ? point() : (last == 'C' || last == 'S' ? p * 2 - control : p);
                control = point();
                auto q = point();
                curve(p, a, control, q);
                p = q;
            } else if (op == 'Q' || op == 'T') {
                control = op == 'Q' ? point() : (last == 'Q' || last == 'T' ? p * 2 - control : p);
                auto q = point();
                curve(p, (control * 2 + p) * (1. / 3), (control * 2 + q) * (1. / 3), q);
                p = q;
            } else if (op == 'A') {
                double rx = number(s), ry = number(s), angle = number(s) * pi / 180;
                auto flag = [&]() {
                    bool bit = take(s, "1");
                    need(bit || take(s, "0"));
                    trim(s, " ,\t\r\n");
                    return bit;
                };
                bool large = flag(), sweep = flag();
                auto q = point();
                arc(p, rx, ry, angle, large, sweep, q);
                p = q;
            } else
                need(false);
            trim(s);
            last = op;
        }
    }
    void shape(S name, const Attributes &a) {
        if (name == "path")
            path(a.get("d"));
        else if (name == "polygon" || name == "polyline") {
            auto s = a.get("points");
            trim(s);
            while (!s.empty()) {
                Point p{number(s), number(s)};
                if (paths.empty())
                    move(p);
                else
                    line(p);
            }
            if (name == "polygon")
                close();
        } else if (name == "line") {
            move({a.value("x1"), a.value("y1")});
            line({a.value("x2"), a.value("y2")});
        } else if (name == "rect") {
            double x = a.value("x"), y = a.value("y"), w = a.value("width"), h = a.value("height");
            need(w >= 0 && h >= 0);
            double rx = std::clamp(a.value("rx", a.value("ry")), 0., w / 2),
                   ry = std::clamp(a.value("ry", rx), 0., h / 2);
            move({x + rx, y});
            line({x + w - rx, y});
            arc({x + w - rx, y}, rx, ry, 0, false, true, {x + w, y + ry});
            line({x + w, y + h - ry});
            arc({x + w, y + h - ry}, rx, ry, 0, false, true, {x + w - rx, y + h});
            line({x + rx, y + h});
            arc({x + rx, y + h}, rx, ry, 0, false, true, {x, y + h - ry});
            line({x, y + ry});
            arc({x, y + ry}, rx, ry, 0, false, true, {x + rx, y});
        } else if (name == "circle" || name == "ellipse") {
            auto x = a.value("cx"), y = a.value("cy"), rx = a.value("rx", a.value("r")),
                 ry = a.value("ry", a.value("r"));
            need(rx >= 0 && ry >= 0);
            move({x + rx, y});
            arc({x + rx, y}, rx, ry, 0, false, true, {x - rx, y});
            arc({x - rx, y}, rx, ry, 0, false, true, {x + rx, y});
        } else
            need(false);
    }
};
// Four subrows and four horizontal samples per output pixel. Intersections
// are accumulated as spans so a thumbnail never needs a large source canvas.
struct Canvas {
    Image &im;
    std::uint64_t remaining = 160000000;
    void charge(std::uint64_t n) {
        need(n <= remaining);
        remaining -= n;
    }
    void paint(const Paths &paths, Color c, double opacity, bool even) {
        if (!c[3] || opacity <= 0)
            return;
        struct Edge {
            Point a, b;
        };
        std::vector<Edge> edges;
        double top = im.height, bottom = 0, left = im.width, right = 0;
        for (auto &path : paths) {
            if (path.size() < 3)
                continue;
            Point a = path.back();
            for (auto b : path) {
                top = std::min(top, b.y);
                bottom = std::max(bottom, b.y);
                left = std::min(left, b.x);
                right = std::max(right, b.x);
                if (a.y != b.y)
                    edges.push_back({a, b});
                a = b;
            }
        }
        if (edges.empty() || left >= right || top >= bottom)
            return;
        int x0 = int(std::floor(std::max(0., left))), x1 = int(std::ceil(std::min(double(im.width), right)));
        int y0 = int(std::floor(std::max(0., top))), y1 = int(std::ceil(std::min(double(im.height), bottom)));
        if (y0 >= y1 || x0 >= x1)
            return;
        charge(std::uint64_t(y1 - y0) * (edges.size() * 4 + x1 - x0));
        std::vector<std::pair<double, int>> crossings;
        std::vector<unsigned> coverage(x1 - x0);
        for (int y = y0; y < y1; ++y) {
            std::fill(coverage.begin(), coverage.end(), 0u);
            for (int sub = 0; sub < 4; ++sub) {
                double row = y + (sub + .5) / 4;
                crossings.clear();
                for (auto [a, b] : edges) {
                    if ((a.y > row) == (b.y > row))
                        continue;
                    double x = a.x + (b.x - a.x) * ((row - a.y) / (b.y - a.y));
                    crossings.emplace_back(x, a.y < b.y ? 1 : -1);
                }
                std::sort(crossings.begin(), crossings.end());
                int previous = 4 * x0, winding = 0;
                for (auto [x, delta] : crossings) {
                    int end = int(std::ceil(4 * std::clamp(x, double(x0), double(x1)) - .5));
                    if (even ? (winding % 2 != 0) : winding != 0) {
                        for (int start = previous; start < end;) {
                            int stop = std::min(end, (start | 3) + 1);
                            coverage[start / 4 - x0] += stop - start;
                            start = stop;
                        }
                    }
                    winding += delta;
                    previous = end;
                }
            }
            auto dst = im.pixels.data() + 4 * (std::size_t(y) * im.width + x0);
            for (unsigned n : coverage) {
                unsigned alpha = unsigned(c[3] * opacity * n / 16 + .5);
                if (alpha) {
                    unsigned tail = dst[3] * (255 - alpha), sum = alpha * 255 + tail;
                    for (unsigned i = 0; i < 3; ++i)
                        dst[i] = Byte((c[i] * alpha * 255 + dst[i] * tail + sum / 2) / sum);
                    dst[3] = Byte((sum + 127) / 255);
                }
                dst += 4;
            }
        }
    }
    void draw(const Geometry &g, const Style &style) {
        paint(g.paths, style.fill, style.opacity * style.fill_alpha, style.even);
        if (!style.stroke[3] || !style.width)
            return;
        auto &m = style.matrix;
        double radius = style.width * .5 * std::sqrt(std::abs(m.a * m.d - m.b * m.c));
        need(radius < 1e7);
        Paths outline;
        for (auto &path : g.paths)
            for (std::size_t i = 1; i < path.size(); ++i) {
                Point a = path[i - 1], b = path[i], d = b - a;
                if (d.norm() < 1e-8)
                    continue;
                Point n = Point{-d.y, d.x} * (radius / d.norm());
                outline.push_back({a + n, b + n, b - n, a - n});
            }
        paint(outline, style.stroke, style.opacity * style.stroke_alpha, false);
    }
};
S name(S &input) {
    auto n =
        std::min(input.size(),
                 input.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ_0123456789:-."));
    need(n > 0 && n <= 256);
    auto out = input.substr(0, n);
    input.remove_prefix(n);
    return out;
}
} // namespace
ExtraImageInfo read_svg(std::span<const Byte> bytes, Image *output, unsigned edge) {
    need(bytes.size() <= 8 * 1024 * 1024);
    S input(reinterpret_cast<const char *>(bytes.data()), bytes.size());
    take(input, "\xef\xbb\xbf");
    struct Node {
        S tag;
        Style style;
    };
    std::vector<Node> stack;
    ExtraImageInfo info;
    unsigned tags = 0, vertices = 200000;
    Image dummy;
    Canvas canvas{output ? *output : dummy};
    while (!input.empty()) {
        trim(input);
        if (input.empty())
            break;
        if (take(input, "<!--")) {
            until(input, "-->");
            continue;
        }
        if (info.format.empty() && take(input, "<?xml ")) {
            until(input, "?>");
            continue;
        }
        need(take(input, "<") && ++tags <= 32000);
        if (take(input, "/")) {
            need(!stack.empty() && name(input) == stack.back().tag);
            trim(input);
            need(take(input, ">"));
            stack.pop_back();
            continue;
        }
        auto tag = name(input);
        trim(input);
        Attributes a;
        while (!input.empty() && input.front() != '/' && input.front() != '>') {
            auto key = name(input);
            trim(input);
            need(take(input, "="));
            trim(input);
            need(!input.empty() && (input.front() == 39 || input.front() == 34));
            auto quote = input.substr(0, 1);
            input.remove_prefix(1);
            auto value = until(input, quote);
            need(value.find('<') == S::npos);
            a.add(key, value);
            trim(input);
        }
        bool leaf = take(input, "/");
        need(take(input, ">"));
        if (tag == "title" || tag == "desc") {
            need(!stack.empty());
            if (!leaf)
                until(input, tag == "title" ? "</title>" : "</desc>");
            continue;
        }
        a.style();
        Style style;
        if (stack.empty()) {
            need(info.format.empty() && tag == "svg");
            auto view = a.get("viewBox");
            double x = 0, y = 0, w = 0, h = 0;
            if (!view.empty()) {
                x = number(view);
                y = number(view);
                w = number(view);
                h = number(view);
                need(view.empty() && w > 0 && h > 0);
            }
            auto dimension = [&](S key, double v) {
                auto text = a.get(key);
                double n = text == "100%" ? v : length(text, v);
                need(n > 0 && n <= 65536);
                return unsigned(std::ceil(n));
            };
            unsigned width = dimension("width", w ? w : 300), height = dimension("height", h ? h : 150);
            need(std::uint64_t(width) * height <= 64 * 1024 * 1024);
            info = {"SVG", width, height};
            if (!output)
                return info;
            if (!w) {
                w = width;
                h = height;
            }
            if (edge && edge < std::max(width, height)) {
                double ratio = double(edge) / std::max(width, height);
                width = std::max(1u, unsigned(width * ratio + .5));
                height = std::max(1u, unsigned(height * ratio + .5));
            }
            *output = {width, height, std::vector<Byte>(std::size_t(width) * height * 4)};
            double sx = width / w, sy = height / h;
            auto aspect = a.get("preserveAspectRatio", "xMidYMid meet");
            if (aspect != "none") {
                need(aspect == "xMidYMid" || aspect == "xMidYMid meet" || aspect == "xMidYMid slice");
                sx = sy = aspect.ends_with("slice") ? std::max(sx, sy) : std::min(sx, sy);
            }
            style.matrix.append({sx, 0, 0, sy, (width - w * sx) / 2 - x * sx, (height - h * sy) / 2 - y * sy});
        } else {
            need(stack.back().tag == "g" || stack.back().tag == "svg");
            need(tag != "svg");
            style = stack.back().style;
        }
        style.set(a);
        if (tag != "g" && tag != "svg" && !style.hidden) {
            Geometry g{style.matrix, {}, vertices};
            g.shape(tag, a);
            canvas.draw(g, style);
        }
        if (!leaf) {
            need(stack.size() < 64);
            stack.push_back({tag, style});
        }
    }
    need(stack.empty() && !info.format.empty());
    return info;
}
} // namespace cpv
