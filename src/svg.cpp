#include "svg.hpp"
#include "deflate.hpp"
#include "png.hpp"
#include "jpeg.hpp"
#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <numbers>
#include <map>
#include <memory>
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
    std::vector<std::pair<S,double>> numeric;
    double value(S key,double def=0)const{
        for(auto [field,v]:numeric)if(field==key)return v;
        return length(get(key),def);
    }
    void add(S name, S value) {
        need(entries.size() < 96 && !name.empty() && !name.starts_with("on"));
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
    } else if (s.starts_with("rgba(")||s.starts_with("rgb(")) {
        bool rgba=take(s,"rgba(");
        if(!rgba)take(s,"rgb(");
        for (int i = 0; i < 3; i++) {
            double v = number(s);
            if(take(s,"%")){v*=2.55;trim(s," ,\r\n\t");}
            need(v >= 0 && v <= 255);
            rgb = rgb * 256 + unsigned(v + .5);
        }
        if (rgba || take(s, "/")) {
            trim(s);
            auto v = number(s);
            if (take(s, "%"))
                v /= 100;
            alpha = unsigned(std::clamp(v, 0., 1.) * 255 + .5);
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
// SVG paint servers are local to this document. Keep coordinates in gradient
// space until the shape's bounds and viewBox transform are known.
struct Gradient {
    bool radial{}, user{};
    Point start{}, end{}, focus{};
    S spread;
    Matrix transform;
    std::vector<std::pair<double,Color>> stops;
    static double fraction(S s){
        auto v=number(s);
        if(take(s,"%"))v/=100;
        need(s.empty());
        return v;
    }
    Gradient(const Attributes& a,bool circle,double width,double height):radial(circle){
        auto units=a.get("gradientUnits","objectBoundingBox");
        user=units=="userSpaceOnUse";
        spread=a.get("spreadMethod","pad");
        need((user||units=="objectBoundingBox")&&(spread=="pad"||spread=="repeat"||spread=="reflect"));
        transform.transform(a.get("gradientTransform"));
        auto pos=[&](S name,S def,double span){
            auto v=a.get(name,def);
            if(user&&!v.ends_with("%"))return length(v);
            return fraction(v)*(user?span:1.);
        };
        if(radial){
            start={pos("cx","50%",width),pos("cy","50%",height)};
            end={pos("r","50%",std::hypot(width,height)/std::sqrt(2.)),0};
            need(end.x >= 0);
            focus = {pos("fx", a.get("cx", "50%"), width), pos("fy", a.get("cy", "50%"), height)};
            auto delta = focus - start;
            if (delta.norm() >= end.x && end.x > 0)
                focus = start + delta * (.999999 * end.x / delta.norm());
        }else{
            start={pos("x1","0%",width),pos("y1","0%",height)};
            end={pos("x2","100%",width),pos("y2","0%",height)};
        }
    }
    void stop(const Attributes& a){
        need(stops.size()<256);
        auto c=color(a.get("stop-color","black"));
        c[3]=unsigned(c[3]*std::clamp(fraction(a.get("stop-opacity","1")),0.,1.)+.5);
        auto t=std::clamp(fraction(a.get("offset","0")),stops.empty()?0.:stops.back().first,1.);
        stops.emplace_back(t,c);
    }
    Color sample(Point p)const{
        const auto v=p-start,axis=end-start;
        double t=1;
        if(radial){
            if (end.x > 0) {
                auto offset = focus - start, ray = p - focus;
                double dot = offset.x * ray.x + offset.y * ray.y;
                double k = end.x * end.x - offset.x * offset.x - offset.y * offset.y;
                need(k > 0);
                t = (dot + std::sqrt(dot * dot + k * (ray.x * ray.x + ray.y * ray.y))) / k;
            }
        }else{
            double len=axis.x*axis.x+axis.y*axis.y;
            if(len>0)t=(axis.x*v.x+axis.y*v.y)/len;
        }
        if(spread=="repeat")t-=std::floor(t);
        if(spread=="reflect")t=1-std::abs(1-(t-2*std::floor(t/2)));
        auto upper=std::upper_bound(stops.begin(),stops.end(),t,[](double k,const auto& stop){return k<stop.first;});
        if(upper==stops.begin())return stops.front().second;
        if(upper==stops.end())return stops.back().second;
        auto& lower=upper[-1];
        t=(t-lower.first)/(upper->first-lower.first);
        Color c{};
        for(unsigned i=0;i<4;++i)c[i]=unsigned(lower.second[i]*(1-t)+upper->second[i]*t+.5);
        return c;
    }
};
Matrix inverse(const Matrix& m){
    auto det=m.a*m.d-m.b*m.c;
    need(std::abs(det)>1e-18);
    return {m.d/det,-m.b/det,-m.c/det,m.a/det,(m.c*m.f-m.d*m.e)/det,(m.b*m.e-m.a*m.f)/det};
}
struct Style {
    S fill_id,stroke_id;
    std::shared_ptr<const std::vector<Byte>> clip;
    Matrix matrix;
    Color fill{0, 0, 0, 255}, stroke{}, ink{0, 0, 0, 255};
    double width = 1, opacity = 1, fill_alpha = 1, stroke_alpha = 1;
    double dash{},offset{};
    bool even = false, hidden = false, normalized = false;
    void set(const Attributes &a) {
        matrix.transform(a.get("transform"));
        if (auto c = a.get("color"); !c.empty())
            ink = color(c);
        auto paint = [&](S name, Color &target,S& id) {
            auto v = a.get(name);
            if (v.empty() || v=="inherit")return;
            id={};
            if(take(v,"url(#")){
                id=until(v,")");
                need(!id.empty()&&v.empty());
                target={0,0,0,255};
            }else target = v == "currentColor" ? ink : color(v);
        };
        paint("fill", fill,fill_id);
        paint("stroke", stroke,stroke_id);
        width = a.value("stroke-width", width);
        need(width >= 0);
        opacity *= std::clamp(a.value("opacity", 1), 0., 1.);
        fill_alpha = std::clamp(a.value("fill-opacity", fill_alpha), 0., 1.);
        stroke_alpha = std::clamp(a.value("stroke-opacity", stroke_alpha), 0., 1.);
        even = a.get("fill-rule", even ? "evenodd" : "nonzero") == "evenodd";
        hidden |= a.get("display") == "none" || a.get("visibility") == "hidden";
        if(auto pattern=a.get("stroke-dasharray","none");pattern!="none"){
            dash=number(pattern);need(dash>=.01&&pattern.empty());
            offset=a.value("stroke-dashoffset");
        }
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
    std::map<S,Gradient> gradients;
    double viewWidth{},viewHeight{};
    std::uint64_t remaining = 160000000;
    void charge(std::uint64_t n) {
        need(n <= remaining);
        remaining -= n;
    }
    void paint(const Paths &paths, Color c, double opacity, bool even, S id,const Matrix& matrix,
               const std::vector<Byte>* clip=nullptr,std::vector<Byte>* mask=nullptr) {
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
        const Gradient* gradient=nullptr;
        Matrix mapping;
        if(!id.empty()){
            auto entry=gradients.find(id);
            need(entry!=gradients.end()&&!entry->second.stops.empty());
            gradient=&entry->second;
            auto m=matrix;
            if(!gradient->user){
                auto back=inverse(matrix);
                double x=1e10,y=1e10,r=-1e10,b=-1e10;
                for(auto& path:paths)for(auto v:path){
                    auto point=back(v);
                    x=std::min(x,point.x); y=std::min(y,point.y);
                    r=std::max(r,point.x); b=std::max(b,point.y);
                }
                if(r<=x||b<=y)return;
                m.append({r-x,0,0,b-y,x,y});
            }
            m.append(gradient->transform);
            mapping=inverse(m);
        }
        int x0 = int(std::floor(std::max(0., left))), x1 = int(std::ceil(std::min(double(im.width), right)));
        int y0 = int(std::floor(std::max(0., top))), y1 = int(std::ceil(std::min(double(im.height), bottom)));
        if (y0 >= y1 || x0 >= x1)
            return;
        charge(std::uint64_t(y1 - y0) * (edges.size() * 4 + x1 - x0));
        // Test each edge against the scanline once for all four subrows.
        std::array<std::vector<std::pair<double, int>>, 4> rows;
        std::vector<unsigned> coverage(x1 - x0);
        for (int y = y0; y < y1; ++y) {
            std::fill(coverage.begin(), coverage.end(), 0u);
            for (auto &row : rows)
                row.clear();
            for (auto [a, b] : edges) {
                if (std::max(a.y,b.y) <= y || std::min(a.y,b.y) >= y+1)
                    continue;
                for (int sub = 0; sub < 4; ++sub) {
                    double row = y + (sub + .5) / 4;
                    if ((a.y > row) == (b.y > row))
                        continue;
                    double x = a.x + (b.x - a.x) * ((row - a.y) / (b.y - a.y));
                    rows[sub].emplace_back(x, a.y < b.y ? 1 : -1);
                }
            }
            for (auto &crossings : rows) {
                std::sort(crossings.begin(), crossings.end());
                int previous = 4 * x0, winding = 0;
                for (auto [x, delta] : crossings) {
                    int end = int(std::ceil(4 * std::clamp(x, double(x0), double(x1)) - .5));
                    if (even ? (winding % 2 != 0) : winding != 0) {
                        // Only the two ends can have fractional coverage.
                        int start = previous;
                        if ((start & 3) && start < end) {
                            int stop = std::min(end, (start | 3) + 1);
                            coverage[start / 4 - x0] += stop - start;
                            start = stop;
                        }
                        for (int i = start / 4; i < end / 4; ++i)
                            coverage[i - x0] += 4;
                        if (start < end && (end & 3))
                            coverage[end / 4 - x0] += end & 3;
                    }
                    winding += delta;
                    previous = end;
                }
            }
            auto dst = im.pixels.data() + 4 * (std::size_t(y) * im.width + x0);
            double px=x0+.5;
            for (unsigned n : coverage) {
                if (!n) {
                    ++px;
                    dst += 4;
                    continue;
                }
                if (gradient) c=gradient->sample(mapping({px,y+.5}));
                ++px;
                unsigned alpha = unsigned(c[3] * opacity * n / 16 + .5);
                if (clip || mask) {
                    auto index = std::size_t(dst - im.pixels.data()) / 4;
                    if (clip)
                        alpha = (alpha * (*clip)[index] + 127) / 255;
                    if (mask) {
                        (*mask)[index] = Byte(std::max<unsigned>((*mask)[index], alpha));
                        dst += 4;
                        continue;
                    }
                }
                if (alpha == 255) {
                    for (unsigned i = 0; i < 3; ++i)
                        dst[i] = Byte(c[i]);
                    dst[3] = 255;
                } else if (alpha) {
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
        paint(g.paths, style.fill, style.opacity * style.fill_alpha, style.even,style.fill_id,style.matrix,style.clip.get());
        if (!style.stroke[3] || !style.width)
            return;
        auto &m = style.matrix;
        double radius = style.width * .5 * std::sqrt(std::abs(m.a * m.d - m.b * m.c));
        need(radius < 1e7);
        Paths outline;
        auto scale=std::sqrt(std::abs(m.a*m.d-m.b*m.c));
        for (auto &path : g.paths){
            double position=style.offset*scale;
            for (std::size_t i = 1; i < path.size(); ++i) {
                Point a = path[i - 1], b = path[i], d = b - a;
                if (d.norm() < 1e-8)
                    continue;
                Point n = Point{-d.y, d.x} * (radius / d.norm());
                auto dash=style.dash*scale;
                if(dash<1e-6)outline.push_back({a+n,b+n,b-n,a-n});
                else{
                    auto len=d.norm();
                    for(double t=0;t<len;){
                        charge(1);
                        auto phase=std::fmod(position+t,2*dash);
                        if(phase<0)phase+=2*dash;
                        auto next=std::min(len,t+std::max(1e-7,(phase<dash?dash:2*dash)-phase));
                        need(next>t&&outline.size()<200000);
                        if(phase<dash){
                            auto start=a+d*(t/len),end=a+d*(next/len);
                            outline.push_back({start+n,end+n,end-n,start-n});
                        }
                        t=next;
                    }
                    position+=len;
                }
            }
        }
        paint(outline, style.stroke, style.opacity * style.stroke_alpha, false,style.stroke_id,style.matrix,style.clip.get());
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
Attributes attributes(S& input,bool& leaf){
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
    leaf = take(input, "/");
    need(take(input, ">"));
    return a;
}
// Index borrowed XML ranges once. Instances re-enter the normal renderer
// with inherited style, shared geometry/work budgets and a bounded stack.
struct Definitions {
    std::map<S, S> nodes;
    explicit Definitions(S input) {
        if (input.find("<use") == S::npos && input.find("<clipPath") == S::npos &&
            input.find("<mask") == S::npos && input.find("<filter") == S::npos)
            return;
        struct Open {
            S tag, id, start;
        };
        std::vector<Open> stack;
        unsigned count = 0;
        while (input.find('<') != S::npos) {
            input.remove_prefix(input.find('<'));
            auto start = input;
            input.remove_prefix(1);
            if (take(input, "!--")) {
                until(input, "-->");
                continue;
            }
            if (take(input, "?")) {
                until(input, "?>");
                continue;
            }
            if (take(input, "![CDATA[")) {
                until(input, "]]>");
                continue;
            }
            if (take(input, "!DOCTYPE")) {
                until(input, ">");
                continue;
            }
            need(++count <= 32000);
            if (take(input, "/")) {
                need(!stack.empty() && name(input) == stack.back().tag);
                trim(input);
                need(take(input, ">"));
            } else {
                auto tag = name(input);
                bool leaf = false;
                auto a = attributes(input, leaf);
                need(stack.size() < 64 && tag != "script" && tag != "foreignObject");
                stack.push_back({tag, a.get("id"), start});
                if (!leaf)
                    continue;
            }
            auto [tag, id, xml] = stack.back();
            stack.pop_back();
            if (!id.empty()) {
                need(id.size() <= 256 && nodes.size() < 8192);
                need(nodes.emplace(id, xml.substr(0, xml.size() - input.size())).second);
            }
        }
        need(stack.empty());
    }
    S find(S key) const {
        need(take(key, "#") && !key.empty() && key.size() <= 256);
        auto it = nodes.find(key);
        need(it != nodes.end());
        return it->second;
    }
};
// Local filter chains operate in the output raster, including when Explorer
// requests a thumbnail. Keep straight BGRA between operations and accumulate
// premultiplied samples during blur to avoid dark transparent fringes.
using Surface = std::vector<Byte>;
struct Region {
    int x, y, w, h;
    static Region bounds(const Image &im) {
        int x=im.width,y=im.height,r=0,b=0;
        for(int j=0;j<int(im.height);++j)
            for(int i=0;i<int(im.width);++i)
                if(im.pixels[4*(j*im.width+i)+3]){
                    x=std::min(x,i);y=std::min(y,j);r=std::max(r,i+1);b=j+1;
                }
        return {x,y,std::max(0,r-x),std::max(0,b-y)};
    }
    void crop(Canvas &canvas,const Attributes &a,S key,Matrix m,Surface &pixels) const {
        auto units=a.get(key,"objectBoundingBox");
        bool relative=units=="objectBoundingBox";
        if(relative)m={double(w),0,0,double(h),double(x),double(y)};
        else need(units=="userSpaceOnUse");
        auto value=[&](S field,S fallback,double span){
            auto v=a.get(field,fallback);
            if(v.ends_with("%"))return Gradient::fraction(v)*(relative?1.:span);
            return length(v);
        };
        double left=value("x","-10%",canvas.viewWidth),top=value("y","-10%",canvas.viewHeight);
        double width=value("width","120%",canvas.viewWidth),height=value("height","120%",canvas.viewHeight);
        need(width>=0 && height>=0);
        auto &im=canvas.im;
        const double det=m.a*m.d-m.b*m.c;
        if(!det || !width || !height){
            std::fill(pixels.begin(),pixels.end(),0);
            return;
        }
        for(unsigned j=0;j<im.height;++j)
            for(unsigned i=0;i<im.width;++i){
                const auto p=4*(j*im.width+i);
                if(!pixels[p+3])continue;
                double u=i+.5-m.e,v=j+.5-m.f;
                double dx=(m.d*u-m.c*v)/det-left,dy=(m.a*v-m.b*u)/det-top;
                if(dx<0 || dy<0 || dx>=width || dy>=height)pixels[p+3]=0;
            }
    }
};
void composite(Surface &dst,const Surface &src) {
    for(size_t i=0;i<src.size();i+=4){
        unsigned a=src[i+3];
        if(!a)continue;
        const unsigned t=dst[i+3]*(255-a),sum=a*255+t;
        for(unsigned k=0;k<3;++k)
            dst[i+k]=Byte((src[i+k]*a*255+dst[i+k]*t+sum/2)/sum);
        dst[i+3]=Byte((sum+127)/255);
    }
}
S local_effect(Canvas &canvas,const Definitions &defs,S ref,S tag,Attributes &a){
    need(take(ref,"url(") && ref.ends_with(")"));
    auto xml=defs.find(clean(ref.substr(0,ref.size()-1)));
    canvas.charge(xml.size());
    need(take(xml,"<") && name(xml)==tag);
    bool leaf=false;
    a=attributes(xml,leaf);
    a.style();
    if(leaf)return {};
    size_t end=xml.rfind("</");
    need(end!=S::npos);
    return xml.substr(0,end);
}
void blur_axis(Surface &pixels, unsigned w,unsigned h,bool vertical,double sigma){
    if(sigma<.01)return;
    need(sigma<=4096);
    const unsigned stride=vertical?w:1, count=vertical?h:w, lanes=vertical?w:h;
    std::vector<Byte> line(4*count);
    // Three separable box passes, choosing the two nearest odd widths
    // to match the requested Gaussian variance.
    const int r=int((std::sqrt(4*sigma*sigma+1)-1)/2);
    const int larger=int(std::round(1.5*(sigma*sigma/(r+1)-r)));
    for(int pass=0;pass<3;++pass){
        const int radius=r+(pass<larger);
        if(!radius)continue;
        for(unsigned lane=0;lane<lanes;++lane){
            auto p=pixels.data()+4*lane*(vertical?1:w);
            int sum[4]{};
            auto add=[&](int pos,int sign){
                if(unsigned(pos)>=count)return;
                const auto q=p+4*pos*stride;
                int alpha=q[3]*sign;
                sum[3]+=alpha;
                for(unsigned k=0;k<3;++k)sum[k]+=alpha*q[k];
            };
            for(int k=0;k<radius && k<int(count);++k)add(k,1);
            for(int i=0;i<int(count);++i){
                add(i+radius,1);
                auto q=line.data()+i*4;
                q[3]=Byte((sum[3]+radius)/(2*radius+1));
                for(unsigned k=0;k<3;++k)q[k]=q[3]?Byte((sum[k]+sum[3]/2)/sum[3]):0;
                add(i-radius,-1);
            }
            for(unsigned i=0;i<count;++i)std::copy_n(line.data()+i*4,4,p+i*4*stride);
        }
    }
}
void filter_layer(Canvas &canvas,const Definitions &defs,S ref,Matrix m) {
    Attributes root;
    auto xml=local_effect(canvas,defs,ref,"filter",root);
    Image &im=canvas.im;
    const auto w=im.width,h=im.height;
    const auto size=im.pixels.size();
    const auto pixels=size/4;
    need(size<=64*1024*1024);
    auto bounds=Region::bounds(im);
    const auto original=m;
    auto units=root.get("primitiveUnits","userSpaceOnUse");
    if(units=="objectBoundingBox")m={double(bounds.w),0,0,double(bounds.h),0,0};
    else need(units=="userSpaceOnUse");
    std::map<S,Surface> saved;
    Surface source=im.pixels;
    auto input=[&](S id)->const Surface& {
        if(id.empty())return im.pixels;
        if(id=="SourceGraphic")return source;
        if(id=="SourceAlpha" && !saved.contains(id)){
            auto &alpha=saved[id];
            alpha.resize(size);
            for(size_t i=3;i<size;i+=4)alpha[i]=source[i];
        }
        auto it=saved.find(id);
        need(it!=saved.end());
        return it->second;
    };
    unsigned count=0;
    for(;;){
        trim(xml);
        if(xml.empty())break;
        if(take(xml,"<!--")){until(xml,"-->");continue;}
        need(take(xml,"<") && ++count<=32);
        S tag=name(xml);
        bool leaf=false;
        auto a=attributes(xml,leaf);
        a.style();
        canvas.charge(pixels*2);
        Surface result=input(a.get("in"));
        const bool shadow=tag=="feDropShadow";
        if(shadow||tag=="feGaussianBlur"){
            auto deviation=a.get("stdDeviation",shadow?"2":"0");
            double x=number(deviation),y=deviation.empty()?x:number(deviation);
            need(x>=0 && y>=0 && deviation.empty() && a.get("edgeMode","none")=="none");
            canvas.charge(6*pixels);
            blur_axis(result,w,h,false,std::hypot(m.a*x,m.c*y));
            blur_axis(result,w,h,true,std::hypot(m.b*x,m.d*y));
        }
        if(shadow || tag=="feOffset"){
            auto dx=a.value("dx",shadow?2:0), dy=a.value("dy",shadow?2:0);
            int x=int(std::round(std::clamp(m.a*dx+m.c*dy,-double(w),double(w))));
            int y=int(std::round(std::clamp(m.b*dx+m.d*dy,-double(h),double(h))));
            Surface moved(size);
            for(int j=std::max(0,-y);j<int(h)-std::max(y,0);++j)
                std::copy_n(result.data()+4*(j*w+std::max(0,-x)),4*(w-std::abs(x)),
                            moved.data()+4*((j+y)*w+std::max(0,x)));
            result.swap(moved);
        }
        if(shadow||tag=="feFlood"){
            auto c=color(a.get("flood-color","black"));
            double a0=std::clamp(a.value("flood-opacity",1),0.,1.)*c[3];
            for(size_t i=0;i<size;i+=4){
                for(unsigned k=0;k<3;++k)result[i+k]=Byte(c[k]);
                result[i+3]=Byte(a0*(shadow?result[i+3]/255.:1.)+.5);
            }
            if(shadow)composite(result,input(a.get("in")));
        }else if(tag=="feColorMatrix"){
            std::array<double,20> mat{};
            auto values=a.get("values");
            auto type=a.get("type","matrix");
            if(type=="matrix"){
                if(values.empty())mat[0]=mat[6]=mat[12]=mat[18]=1;
                else for(auto &v:mat)v=number(values);
            }else if(type=="luminanceToAlpha"){
                mat[15]=.2126;mat[16]=.7152;mat[17]=.0722;
            }else{
                need(type=="saturate");
                double sat=values.empty()?1:number(values);
                constexpr double luma[]={.213,.715,.072};
                for(unsigned i=0;i<3;++i)
                    for(unsigned j=0;j<3;++j)mat[5*i+j]=(1-sat)*luma[j]+(i==j?sat:0);
                mat[18]=1;
            }
            need(values.empty());
            for(size_t j=0;j<size;j+=4){
                double v[]={double(result[j+2]),double(result[j+1]),double(result[j]),double(result[j+3]),255.};
                for(unsigned i=0;i<4;++i){
                    double t=0;
                    for(unsigned k=0;k<5;++k)t+=v[k]*mat[5*i+k];
                    result[j+(i==3?3:2-i)]=Byte(std::clamp(t,0.,255.)+.5);
                }
            }
        }else if(tag=="feComposite" || tag=="feBlend"){
            auto op=a.get("operator","over");
            need(a.get("mode","normal")=="normal");
            auto &second=input(a.get("in2","SourceGraphic"));
            if(op=="over"){
                Surface back=second;
                composite(back,result);
                result.swap(back);
            }else{
                need(op=="in" || op=="out");
                for(size_t j=3;j<size;j+=4)
                    result[j]=Byte((result[j]*(op=="in"?second[j]:255-second[j])+127)/255);
            }
        }else if(tag=="feMerge"){
            need(!leaf);
            std::fill(result.begin(),result.end(),0);
            for(;;){
                trim(xml);
                if(!xml.starts_with("<feMergeNode"))break;
                xml.remove_prefix(12);
                bool simple=false;
                auto entry=attributes(xml,simple);
                canvas.charge(pixels);
                composite(result,input(entry.get("in")));
                if(!simple){trim(xml);need(take(xml,"</feMergeNode>"));}
            }
        }else need(tag=="feGaussianBlur" || tag=="feOffset");
        if(!leaf){
            trim(xml);
            need(take(xml,"</") && name(xml)==tag);
            trim(xml);need(take(xml,">"));
        }
        if(auto id=a.get("result");!id.empty()){
            need(saved.size()<8 && (saved.size()+1)*size<=96*1024*1024 && !id.starts_with("Source"));
            saved[id]=result;
        }
        im.pixels.swap(result);
    }
    bounds.crop(canvas,root,"filterUnits",original,im.pixels);
}
struct Effect {
    S mask,filter;
    Surface background,subject;
    Matrix matrix;
    double opacity{};
    bool alpha{};
    Attributes maskRegion;
    Region bounds{};
    std::shared_ptr<const Surface> clip;
};
void clip(Canvas &canvas, Style &style, S ref, const Definitions &defs, unsigned &vertices) {
    need(take(ref, "url(") && ref.ends_with(")"));
    auto input = defs.find(clean(ref.substr(0, ref.size() - 1)));
    canvas.charge(input.size());
    need(take(input, "<clipPath"));
    bool leaf = false;
    auto a = attributes(input, leaf);
    need(!leaf && a.get("clipPathUnits", "userSpaceOnUse") == "userSpaceOnUse");
    auto matrix = style.matrix;
    matrix.transform(a.get("transform"));
    auto pixels = std::size_t(canvas.im.width) * canvas.im.height;
    canvas.charge(pixels * 3);
    auto mask = std::make_shared<std::vector<Byte>>(pixels);
    for (;;) {
        trim(input);
        if (take(input, "</clipPath"))
            break;
        if (take(input, "<!--")) {
            until(input, "-->");
            continue;
        }
        need(take(input, "<"));
        auto tag = name(input);
        auto shape = attributes(input, leaf);
        shape.style();
        auto local = matrix;
        local.transform(shape.get("transform"));
        Geometry g{local, {}, vertices};
        g.shape(tag, shape);
        canvas.paint(g.paths, {0, 0, 0, 255}, 1, shape.get("clip-rule") == "evenodd", {}, local, nullptr, mask.get());
        if (!leaf) {
            trim(input);
            need(take(input, "</") && name(input) == tag);
            trim(input);
            need(take(input, ">"));
        }
    }
    if (style.clip)
        for (size_t i = 0; i < pixels; ++i)
            (*mask)[i] = Byte(((*mask)[i] * (*style.clip)[i] + 127) / 255);
    style.clip = std::move(mask);
}
std::vector<Byte> base64(S src){
    static constexpr auto digits = [] {
        constexpr S alphabet="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
        std::array<Byte,256> table{};
        table.fill(255);
        for (unsigned i = 0; i < alphabet.size(); ++i)
            table[Byte(alphabet[i])] = Byte(i);
        return table;
    }();
    std::vector<Byte> result;
    result.reserve(src.size()/4*3);
    unsigned value=0,bits=0,padding=0;
    for(char c:src){
        auto v = digits[Byte(c)];
        if (v == 255) {
            if (space.find(c) != S::npos) continue;
            need(c == '=' && ++padding <= 2);
            continue;
        }
        need(!padding);
        value=(value<<6)|unsigned(v);
        bits+=6;
        if(bits>=8){
            bits-=8;
            result.push_back(Byte(value>>bits));
        }
    }
    need(bits==2*padding&&!(value&((1u<<bits)-1)));
    return result;
}
void embedded(Canvas& canvas,const Attributes& a,const Style& style){
    auto ref=a.get("href",a.get("xlink:href"));
    bool png=take(ref,"data:image/png;base64,");
    need(png||take(ref,"data:image/jpeg;base64,"));
    auto data=base64(ref);
    if(png){
        need(data.size()>=24&&has_png_signature(data));
        auto dimension=[&](unsigned i){
            unsigned v=0;
            for(unsigned n=0;n<4;++n)v=v*256+data[i+n];
            return v;
        };
        need(std::uint64_t(dimension(16))*dimension(20)<=16*1024*1024);
    }
    // Only raster decoders can be reached. No recursive SVG or file/URL resolution.
    auto src=png?decode_png(data):decode_jpeg(data);
    auto& out=canvas.im;
    canvas.charge(std::uint64_t(out.width)*out.height+std::uint64_t(src.width)*src.height);
    auto m=style.matrix;
    double x=a.value("x"),y=a.value("y"),w=a.value("width",src.width),h=a.value("height",src.height);
    need(w>0&&h>0);
    double sx=w/src.width,sy=h/src.height;
    if(a.get("preserveAspectRatio")!="none")sx=sy=std::min(sx,sy);
    m.append({sx,0,0,sy,x+(w-sx*src.width)/2,y+(h-sy*src.height)/2});
    double det=m.a*m.d-m.b*m.c;
    need(std::abs(det)>1e-14);
    // A raster wrapped at its native size needs no interpolation.
    if (!style.clip && style.opacity == 1 && m.a == 1 && m.d == 1 && m.b == 0 && m.c == 0 &&
        m.e == 0 && m.f == 0 && src.width == out.width && src.height == out.height) {
        bool opaque = true;
        for (size_t i = 3; i < src.pixels.size(); i += 4)
            if (src.pixels[i] != 255) {
                opaque = false;
                break;
            }
        if (opaque) {
            out.pixels.swap(src.pixels);
            return;
        }
    }
    for(unsigned row=0;row<out.height;++row)for(unsigned col=0;col<out.width;++col){
        double dx=col+.5-m.e,dy=row+.5-m.f;
        double u=(dx*m.d-dy*m.c)/det,v=(dy*m.a-dx*m.b)/det;
        if(u<0||u>=src.width||v<0||v>=src.height)continue;
        auto dst=out.pixels.data()+4*(std::size_t(row)*out.width+col);
        u=std::max(0.,u-.5);v=std::max(0.,v-.5);
        auto x0=unsigned(u),y0=unsigned(v);
        double alpha=0,channels[3]{};
        for(unsigned j=0;j<2;++j)for(unsigned i=0;i<2;++i){
            auto p=src.pixels.data()+4*(std::size_t(std::min(y0+j,src.height-1))*src.width+std::min(x0+i,src.width-1));
            double weight=(i?u-x0:1-(u-x0))*(j?v-y0:1-(v-y0))*style.opacity*p[3];
            alpha+=weight;
            for(unsigned k=0;k<3;++k)channels[k]+=weight*p[k];
        }
        if (style.clip) {
            double coverage = (*style.clip)[std::size_t(row) * out.width + col] / 255.;
            alpha *= coverage;
            for (auto &value : channels)
                value *= coverage;
        }
        auto tail=(1-alpha/255)*dst[3];
        if(alpha+tail>0){
            for(unsigned k=0;k<3;++k)dst[k]=Byte(std::clamp((channels[k]+dst[k]*tail)/(alpha+tail)+.5,0.,255.));
            dst[3]=Byte(std::clamp(alpha+tail+.5,0.,255.));
        }
    }
}
// Small built-in outline-independent Latin fallback. No external font loading.
void lettering(Geometry& g,S str,const Attributes& a){
    constexpr S keys="ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789()-+.:/";
    constexpr unsigned glyphs[][7]={
        {14,17,17,31,17,17,17},{30,17,17,30,17,17,30},{15,16,16,16,16,16,15},
        {30,17,17,17,17,17,30},{31,16,16,30,16,16,31},{31,16,16,30,16,16,16},
        {15,16,16,19,17,17,15},{17,17,17,31,17,17,17},{14,4,4,4,4,4,14},
        {7,2,2,2,2,18,12},{17,18,20,24,20,18,17},{16,16,16,16,16,16,31},
        {17,27,21,21,17,17,17},{17,25,21,21,19,17,17},{14,17,17,17,17,17,14},
        {30,17,17,30,16,16,16},{14,17,17,17,21,18,13},{30,17,17,30,20,18,17},
        {15,16,16,14,1,1,30},{31,4,4,4,4,4,4},{17,17,17,17,17,17,14},
        {17,17,17,17,17,10,4},{17,17,17,17,21,21,10},{17,17,10,4,10,17,17},
        {17,17,10,4,4,4,4},{31,1,2,4,8,16,31},
        {14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,2,4,8,31},
        {30,1,1,14,1,1,30},{2,6,10,18,31,2,2},{31,16,16,30,1,1,30},
        {14,16,16,30,17,17,14},{31,1,2,4,8,8,8},{14,17,17,14,17,17,14},
        {14,17,17,15,1,1,14},{2,4,8,8,8,4,2},{8,4,2,2,2,4,8},
        {0,0,0,31,0,0,0},{0,4,4,31,4,4,0},{0,0,0,0,0,0,4},{0,0,4,0,0,4,0},{1,1,2,4,8,16,16}
    };
    static_assert(std::size(glyphs)==keys.size());
    double size=a.value("font-size",16),x=a.value("x"),y=a.value("y");
    need(size>=0&&size<=4096&&str.size()<=2048);
    auto anchor=a.get("text-anchor");
    double dx=size/10,dy=size/9;
    x-=(anchor=="middle"?.5:anchor=="end"?1.:0.)*double(str.size())*dx*6;
    for(char ch:str){
        const bool lower=ch>='a'&&ch<='z';
        auto k=keys.find(lower?char(ch-'a'+'A'):ch);
        if(k!=S::npos)for(unsigned row=0;row<7;++row){
            double h=lower?dy*.8:dy;
            for(unsigned i=0;i<5;++i){
                if(!(glyphs[k][row]&(16>>i)))continue;
                auto u=x+i*dx,v=y-(7-row)*h;
                g.move({u,v});g.line({u+dx,v});g.line({u+dx,v+h});g.line({u,v+h});g.close();
            }
        }
        x+=6*dx;
    }
}
double clock_ms(S s){
    auto v=number(s);
    need((s=="ms"||s=="s")&&v>0);
    return std::max(1.,v*(s=="s"?1000:1));
}
// Simple author rules, ordered by ID, class, tag and source order.
// External stylesheets, scripting and complex selectors are not evaluated.
void cascade(Attributes &a, S tag, S css) {
    struct Rule {
        unsigned specificity;
        S declarations;
    };
    std::vector<Rule> matches;
    auto classes = a.get("class");
    need(classes.size() <= 2048);
    auto hasClass = [&](S key) {
        auto names = classes;
        while (!names.empty()) {
            trim(names);
            auto token = names.substr(0, names.find_first_of(space));
            if (token == key)
                return true;
            names.remove_prefix(token.size());
        }
        return false;
    };
    unsigned checked = 0;
    while (!css.empty()) {
        trim(css);
        if (take(css, "/*")) {
            until(css, "*/");
            continue;
        }
        if (css.find('{') == S::npos)
            break;
        auto selectors = clean(until(css, "{"));
        size_t n = 0;
        unsigned depth = 1;
        while (n < css.size() && depth) {
            char ch = css[n++];
            if (ch == '{')
                ++depth;
            if (ch == '}')
                --depth;
        }
        need(!depth);
        auto declarations = css.substr(0, n - 1);
        css.remove_prefix(n);
        if (selectors.starts_with("@"))
            continue;
        unsigned best = 0;
        while (!selectors.empty()) {
            auto next = selectors.find(',');
            auto sel = clean(selectors.substr(0, next));
            selectors = next == S::npos ? S{} : selectors.substr(next + 1);
            if (sel.empty() || sel.find_first_of(" >+~:[\t\r\n") != S::npos)
                continue;
            auto element = sel.substr(0, sel.find_first_of(".#"));
            if (!element.empty() && element != "*" && element != tag)
                continue;
            sel.remove_prefix(element.size());
            unsigned score = element.empty() || element == "*" ? 1 : 2;
            while (!sel.empty()) {
                bool id = sel.front() == '#';
                sel.remove_prefix(1);
                auto token = sel.substr(0, sel.find_first_of(".#"));
                need(++checked <= 512);
                if (token.empty() || !(id ? a.get("id") == token : hasClass(token))) {
                    score = 0;
                    break;
                }
                score += id ? 65536 : 64;
                sel.remove_prefix(token.size());
            }
            best = std::max(score, best);
        }
        if (best) {
            need(matches.size() < 64);
            matches.push_back({best, declarations});
        }
    }
    std::stable_sort(matches.begin(), matches.end(), [](auto l, auto r) { return l.specificity < r.specificity; });
    for (auto rule : matches) {
        Attributes parsed;
        parsed.add("style", rule.declarations);
        parsed.style();
        for (auto [key, val] : parsed.entries)
            if (key != "style" && key != "transform")
                a.add(key, val);
    }
}
struct Timeline {
    double ms{};
    S css;
    bool active{};
    void apply(Attributes& a,S tag,S& input,bool leaf,Matrix& transform,unsigned& vertices){
        if(!css.empty()){
            auto action=a.get("animation");
            if(!action.empty()){
                auto id=until(action," ");trim(action);
                double duration=clock_ms(until(action," "));
                auto key=css.find("@keyframes "+std::string(id));
                if(key!=S::npos){
                    auto start=css.substr(key);
                    auto angle=[&](){
                        until(start,"rotate(");
                        auto degrees=until(start,"deg)");
                        return number(degrees);
                    };
                    auto from=angle(),to=angle();
                    auto anchor=a.get("transform-origin","0 0");
                    auto x=length(until(anchor," ")),y=length(clean(anchor));
                    double t=ms/duration;
                    t=action.find("infinite")!=S::npos?t-std::floor(t):std::min(1.,t);
                    double r=(from+t*(to-from))*pi/180;
                    transform.append({1,0,0,1,x,y});
                    transform.append({std::cos(r),std::sin(r),-std::sin(r),std::cos(r)});
                    transform.append({1,0,0,1,-x,-y});
                    active=true;
                }
            }
        }
        if(leaf)return;
        for(unsigned i=0;;++i){
            trim(input);
            if(!input.starts_with("<animate"))return;
            need(i<16);
            input.remove_prefix(1);
            auto kind=name(input);
            bool empty=false;
            auto anim=attributes(input,empty);
            need(empty);
            double period=clock_ms(anim.get("dur"));
            double phase=ms/period;
            auto repeat=anim.get("repeatCount","1");
            if(repeat=="indefinite"||phase<length(repeat))phase-=std::floor(phase);
            else if(anim.get("fill")=="freeze")phase=1;
            else continue;
            active=true;
            if(kind=="animateTransform"){
                need(anim.get("attributeName")=="transform");
                auto type=anim.get("type");
                auto vector=[&](S v){
                    std::array<double,3> args{};
                    args[0]=number(v);
                    if(type=="rotate"){
                        if(!v.empty()){args[1]=number(v);args[2]=number(v);}
                    }else{
                        need(type=="translate"||type=="scale");
                        args[1]=v.empty()?(type=="scale"?args[0]:0):number(v);
                    }
                    need(v.empty());
                    return args;
                };
                auto from=vector(anim.get("from")),to=vector(anim.get("to"));
                for(unsigned j=0;j<3;++j)from[j]+=(to[j]-from[j])*phase;
                auto [x,y,z]=from;
                if(type=="translate")transform.append({1,0,0,1,x,y});
                else if(type=="scale")transform.append({x,0,0,y});
                else{
                    auto r=x*pi/180;
                    transform.append({1,0,0,1,y,z});
                    transform.append({std::cos(r),std::sin(r),-std::sin(r),std::cos(r)});
                    transform.append({1,0,0,1,-y,-z});
                }
            }else if(kind=="animateMotion"){
                Geometry route{{},{},vertices};
                route.path(anim.get("path"));
                need(route.paths.size()==1&&!route.paths.front().empty());
                const auto& line=route.paths.front();
                double total=0;
                for(size_t j=1;j<line.size();++j)total+=(line[j]-line[j-1]).norm();
                double distance=total*phase;
                Point pos=line.front();
                for(size_t j=1;j<line.size();++j){
                    auto delta=line[j]-line[j-1];
                    auto span=delta.norm();
                    if(span>0&&distance<=span){pos=line[j-1]+delta*(distance/span);break;}
                    pos=line[j];distance-=span;
                }
                transform.append({1,0,0,1,pos.x,pos.y});
            }else{
                need(kind=="animate");
                auto key=anim.get("attributeName");
                need(key=="r"||key=="x"||key=="y"||key=="cx"||key=="cy"||key=="opacity"||
                     key=="stroke-dashoffset"||key=="width"||key=="height"||key=="fill-opacity");
                std::vector<double> values;
                auto list=anim.get("values");
                if(list.empty())values={anim.value("from",a.value(key)),anim.value("to")};
                else while(!list.empty()){
                    need(values.size()<1024);
                    values.push_back(number(list));
                    if(!list.empty())need(take(list,";"));
                }
                need(values.size()>=2);
                double t=phase*double(values.size()-1);
                auto index=std::min(values.size()-2,std::size_t(t));
                a.numeric.emplace_back(key,values[index]+(t-double(index))*(values[index+1]-values[index]));
            }
        }
    }
};
} // namespace
bool has_svg_signature(std::span<const std::uint8_t> bytes) noexcept {
    if(bytes.size()<4)return false;
    if(bytes[0]==31&&bytes[1]==139&&bytes[2]==8)return true;
    S prefix(reinterpret_cast<const char*>(bytes.data()),std::min<size_t>(bytes.size(),4096));
    take(prefix,"\xef\xbb\xbf");
    trim(prefix);
    return prefix.starts_with("<")&&prefix.find("<svg")!=S::npos;
}
ExtraImageInfo read_svg(std::span<const Byte> bytes, Image *output, unsigned edge, std::uint64_t elapsed, bool* animated) {
    Timeline timeline{double(elapsed),{},false};
    need(bytes.size() <= 8 * 1024 * 1024);
    std::vector<Byte> xml;
    if(bytes.size()>=2&&bytes[0]==31&&bytes[1]==139){
        xml=deflate::inflate_gzip(bytes,8*1024*1024);
        bytes=xml;
    }
    S input(reinterpret_cast<const char *>(bytes.data()), bytes.size());
    take(input, "\xef\xbb\xbf");
    struct Node {
        S tag;
        Style style;
        std::unique_ptr<Effect> effect{};
    };
    std::vector<Node> stack;
    Definitions defs(output?input:S{});
    struct Instance{ S xml,rest;size_t depth; };
    std::vector<Instance> instances;
    ExtraImageInfo info;
    unsigned tags = 0, vertices = 200000;
    Image dummy;
    Canvas canvas{output ? *output : dummy,{}};
    Gradient* activeGradient=nullptr;
    std::uint64_t layerBytes=0;
    auto close=[&](){
        auto fx=std::move(stack.back().effect);
        stack.pop_back();
        if(!fx)return;
        auto &im=canvas.im;
        const auto bytes=im.pixels.size();
        if(!fx->filter.empty())filter_layer(canvas,defs,fx->filter,fx->matrix);
        if(!fx->mask.empty()){
            // Run the mask through the same renderer and work limits as
            // the subject. Only local references may enter the stack.
            need(instances.size()<16 && layerBytes+bytes<=192*1024*1024);
            Attributes attr;
            auto xml=local_effect(canvas,defs,fx->mask,"mask",attr);
            fx->mask=fx->filter={};
            auto mode=attr.get("mask-type","luminance");
            need(mode=="alpha"||mode=="luminance");
            fx->alpha=mode=="alpha";
            fx->bounds=Region::bounds(im);
            fx->maskRegion=attr;
            Style mask;
            mask.matrix=fx->matrix;
            auto units=attr.get("maskContentUnits","userSpaceOnUse");
            if(units=="objectBoundingBox"){
                auto b=fx->bounds;
                mask.normalized=true;
                mask.matrix={double(b.w),0,0,double(b.h),double(b.x),double(b.y)};
            }else need(units=="userSpaceOnUse");
            mask.set(attr);
            layerBytes+=bytes;
            fx->subject=std::move(im.pixels);
            im.pixels.assign(bytes,0);
            stack.push_back({"g",mask,std::move(fx)});
            instances.push_back({xml,input,stack.size()});
            input=xml;
            return;
        }
        if(!fx->subject.empty()){
            fx->bounds.crop(canvas,fx->maskRegion,"maskUnits",fx->matrix,im.pixels);
            for(size_t i=0;i<bytes;i+=4){
                auto q=im.pixels.data()+i;
                unsigned l=fx->alpha?255:(54*q[2]+183*q[1]+19*q[0]+128)/256;
                auto &a=fx->subject[i+3];
                a=Byte((a*l*q[3]+32512)/65025);
            }
            im.pixels.swap(fx->subject);
            layerBytes-=bytes;
        }
        if(fx->opacity!=1 || fx->clip)
            for(size_t i=3;i<bytes;i+=4)
                im.pixels[i]=Byte(im.pixels[i]*fx->opacity*(fx->clip?(*fx->clip)[i/4]/255.:1.)+.5);
        composite(fx->background,im.pixels);
        im.pixels.swap(fx->background);
        layerBytes-=bytes;
    };
    for (;;) {
        trim(input);
        if (input.empty()) {
            if (instances.empty())
                break;
            auto i = instances.back();
            instances.pop_back();
            need(stack.size() == i.depth && stack.back().tag == "g");
            input = i.rest;
            close();
            continue;
        }
        if (take(input, "<!--")) {
            until(input, "-->");
            continue;
        }
        if (info.format.empty() && take(input, "<?xml ")) {
            until(input, "?>");
            continue;
        }
        if(info.format.empty()&&take(input,"<!DOCTYPE svg ")){
            auto type=until(input,">");
            need(type.starts_with("PUBLIC ")&&type.find_first_of("<[&")==S::npos);
            continue;
        }
        auto start=input;
        need(take(input, "<") && ++tags <= 32000);
        if (take(input, "/")) {
            need(!stack.empty() && name(input) == stack.back().tag);
            trim(input);
            need(take(input, ">"));
            if(stack.back().tag=="linearGradient"||stack.back().tag=="radialGradient")activeGradient=nullptr;
            close();
            continue;
        }
        auto tag = name(input);
        bool leaf=false;
        Attributes a=attributes(input,leaf);
        if (tag == "metadata") {
            need(!stack.empty());
            if (!leaf)
                until(input, "</metadata>");
            continue;
        }
        if (tag == "clipPath" || tag=="filter" || tag=="mask" || (!stack.empty() && stack.back().tag == "defs" && tag != "linearGradient" &&
                                  tag != "radialGradient" && tag != "style" && tag != "title" && tag != "desc")) {
            need(!stack.empty() && tag != "script" && tag != "foreignObject");
            if (!leaf) {
                auto it = defs.nodes.find(a.get("id"));
                need(it != defs.nodes.end() && it->second.data() == start.data());
                input = start.substr(it->second.size());
            }
            continue;
        }
        if (tag != "image" && tag != "use")
            need(a.get("href").empty() && a.get("xlink:href").empty());
        if (tag == "title" || tag == "desc") {
            need(!stack.empty());
            if (!leaf)
                until(input, tag == "title" ? "</title>" : "</desc>");
            continue;
        }
        if(tag=="style"){
            need(!stack.empty()&&!leaf);
            timeline.css=clean(until(input,"</style>"));
            if (take(timeline.css, "<![CDATA[")) {
                need(timeline.css.ends_with("]]>"));
                timeline.css.remove_suffix(3);
            }
            need(timeline.css.size() <= 32768);
            for (auto refs = timeline.css; refs.find("url(") != S::npos;) {
                until(refs, "url(");
                need(refs.starts_with("#"));
            }
            continue;
        }
        if (!timeline.css.empty()) {
            canvas.charge(timeline.css.size());
            cascade(a, tag, timeline.css);
        }
        a.style();
        if(!stack.empty()){
            auto parent=stack.back().tag;
            if(tag=="defs"||tag=="linearGradient"||tag=="radialGradient"){
                need(!activeGradient&&stack.size()<64&&(parent=="svg"||parent=="g"||parent=="defs"));
                if(tag!="defs"){
                    auto id=a.get("id");
                    need(!leaf&&!id.empty()&&id.size()<=256&&canvas.gradients.size()<1024);
                    auto [it,ok]=canvas.gradients.try_emplace(id,a,tag=="radialGradient",canvas.viewWidth,canvas.viewHeight);
                    need(ok);
                    activeGradient=&it->second;
                }
                if(!leaf)stack.push_back({tag,{}});
                continue;
            }
            if(tag=="stop"){
                need(activeGradient!=nullptr);
                activeGradient->stop(a);
                if(!leaf){trim(input);need(take(input,"</stop>"));}
                continue;
            }
        }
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
            canvas.viewWidth=w;canvas.viewHeight=h;
            if (edge && edge < std::max(width, height)) {
                double ratio = double(edge) / std::max(width, height);
                width = std::max(1u, unsigned(width * ratio + .5));
                height = std::max(1u, unsigned(height * ratio + .5));
            }
            *output = {width, height, std::vector<Byte>(std::size_t(width) * height * 4)};
            double sx = width / w, sy = height / h;
            auto aspect = a.get("preserveAspectRatio", "xMidYMid meet");
            double alignX=.5,alignY=.5;
            if (aspect != "none") {
                auto align = [](S a) {
                    need(a == "Min" || a == "Mid" || a == "Max");
                    return a == "Min" ? 0. : a == "Mid" ? .5 : 1.;
                };
                need(aspect.size() >= 8 && aspect[0] == 'x' && aspect[4] == 'Y');
                alignX = align(aspect.substr(1, 3));
                alignY = align(aspect.substr(5, 3));
                auto mode = clean(aspect.substr(8));
                need(mode.empty() || mode == "slice" || mode == "meet");
                sx = sy = aspect.ends_with("slice") ? std::max(sx, sy) : std::min(sx, sy);
            }
            style.matrix.append({sx, 0, 0, sy, (width - w * sx)*alignX - x*sx, (height - h * sy)*alignY - y*sy});
        } else {
            need(stack.back().tag == "g" || stack.back().tag == "svg");
            need(tag != "svg");
            style = stack.back().style;
        }
        timeline.apply(a,tag,input,leaf,style.matrix,vertices);
        if(tag!="svg"){
            for(S key:{"x","x1","x2","cx","rx","width","y","y1","y2","cy","ry","height","r"}){
                auto v=a.get(key);
                if(!v.ends_with("%"))continue;
                bool horizontal=key.starts_with("x")||key.ends_with("x")||key=="width";
                auto span=key=="r"?std::hypot(canvas.viewWidth,canvas.viewHeight)/std::sqrt(2.):
                          horizontal?canvas.viewWidth:canvas.viewHeight;
                a.numeric.emplace_back(key,Gradient::fraction(v)*(style.normalized?1.:span));
            }
        }
        style.set(a);
        if (auto ref = a.get("clip-path", "none"); ref != "none" && !style.hidden)
            clip(canvas, style, ref, defs, vertices);
        std::unique_ptr<Effect> effect;
        auto filter=a.get("filter","none"), mask=a.get("mask","none");
        if(!style.hidden && (filter!="none" || mask!="none")){
            auto &pixels=canvas.im.pixels;
            layerBytes+=pixels.size();
            need(layerBytes<=192*1024*1024);
            canvas.charge(pixels.size());
            effect=std::make_unique<Effect>();
            effect->matrix=style.matrix;
            effect->opacity=std::exchange(style.opacity,1.);
            effect->clip=std::move(style.clip);
            if(filter!="none")effect->filter=filter;
            if(mask!="none")effect->mask=mask;
            effect->background=std::move(pixels);
            pixels.assign(effect->background.size(),0);
        }
        if (tag == "use") {
            if (!leaf) {
                trim(input);
                need(take(input, "</use>"));
            }
            auto xml = defs.find(a.get("href", a.get("xlink:href")));
            need(instances.size() < 16 && stack.size() < 64);
            for (auto i : instances)
                need(i.xml.data() != xml.data());
            canvas.charge(xml.size());
            style.matrix.append({1, 0, 0, 1, a.value("x"), a.value("y")});
            stack.push_back({"g", style,std::move(effect)});
            instances.push_back({xml, input, stack.size()});
            input = xml;
            continue;
        }
        if(tag=="image"&&!style.hidden)embedded(canvas,a,style);
        else if (tag != "g" && tag != "svg" && !style.hidden) {
            Geometry g{style.matrix, {}, vertices};
            if(tag=="text"){
                if(!leaf)lettering(g,until(input,"</text>"),a);
                leaf=true;
            }else g.shape(tag, a);
            canvas.draw(g, style);
        }
        if (!leaf || effect) {
            need(stack.size() < 64);
            stack.push_back({tag, style,std::move(effect)});
            if(leaf)close();
        }
    }
    need(stack.empty() && !info.format.empty());
    if(animated)*animated=timeline.active;
    return info;
}
bool SvgPlayback::advance(){
    Image next;
    read_svg(bytes_,&next,0,(index_+1)*40);
    image_=std::move(next);
    ++index_;
    return true;
}
} // namespace cpv
