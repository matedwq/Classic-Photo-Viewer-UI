#include "read_number.hpp"
#include "deflate.hpp"
#include "document_zip.hpp"
#include <bit>
#include "scene.hpp"
#include "svg.hpp"
#include <algorithm>
#include <charconv>
#include <cmath>
#include <map>
#include <numbers>
#include <string>

namespace cpv::scene {
namespace {
using Str = std::string;
// A bounded JSON tree. Keep the document, never evaluate expressions or load URLs.
struct Value {
    Str str;
    double n{};
    std::map<Str, Value, std::less<>> fields;
    std::vector<Value> list;
    bool exists{};
    static const Value &missing() {
        static Value nil;
        return nil;
    }
    const Value &operator[](S name) const {
        auto it = fields.find(name);
        return it == fields.end() ? missing() : it->second;
    }
    const Value &at(size_t i) const { return i < list.size() ? list[i] : missing(); }
    double val(double fallback = 0) const { return exists ? (list.empty() ? n : list[0].n) : fallback; }
};
struct Parser {
    S s;
    unsigned left = 400000;
    void space() { s.remove_prefix(std::min(s.size(), s.find_first_not_of(" \t\r\n"))); }
    bool eat(char c) {
        space();
        if (s.empty() || s.front() != c)
            return false;
        s.remove_prefix(1);
        return true;
    }
    char get() {
        require(!s.empty());
        char c = s.front();
        s.remove_prefix(1);
        return c;
    }
    Str string() {
        require(eat('"'));
        Str out;
        for (;;) {
            char c = get();
            if (c == '"')
                return out;
            require(static_cast<unsigned char>(c) >= 32);
            if (c == '\\') {
                c = get();
                if (c == 'u') {
                    unsigned k = 0;
                    require(s.size() >= 4);
                    auto r = ::cpv::read_number(s.data(), s.data() + 4, k, 16);
                    require(r.ptr == s.data() + 4);
                    s.remove_prefix(4);
                    if (k >= 128) {
                        if (k >= 2048) {
                            out += char(224 | (k >> 12));
                            out += char(128 | ((k >> 6) & 63));
                        } else
                            out += char(192 | (k >> 6));
                        c = char(128 | (k & 63));
                    } else
                        c = char(k);
                } else {
                    require(S("\\\"/bfnrt").find(c) != S::npos);
                    if (c == 'n' || c == 'r' || c == 't')
                        c = ' ';
                }
            }
            out += c;
        }
    }
    Value read(unsigned depth = 0) {
        require(depth <= 60 && left--);
        space();
        Value v;
        v.exists = true;
        if (eat('{')) {
            if (!eat('}')) {
                do {
                    auto k = string();
                    require(k.size() <= 1024 && eat(':'));
                    auto value = read(depth + 1);
                    v.fields.insert_or_assign(std::move(k), std::move(value));
                } while (eat(','));
                require(eat('}'));
            }
        } else if (eat('[')) {
            if (!eat(']')) {
                do {
                    v.list.push_back(read(depth + 1));
                } while (eat(','));
                require(eat(']'));
            }
        } else if (s.starts_with('"'))
            v.str = string();
        else if (s.starts_with("true")) {
            v.n = 1;
            s.remove_prefix(4);
        } else if (s.starts_with("false"))
            s.remove_prefix(5);
        else if (s.starts_with("null")) {
            s.remove_prefix(4);
            v.exists = false;
        } else {
            require(!s.empty());
            auto r = ::cpv::read_number(s.data(), s.data() + s.size(), v.n);
            require(r.ec == std::errc{} && std::abs(v.n) <= 1e18);
            s.remove_prefix(r.ptr - s.data());
        }
        return v;
    }
    Value parse() {
        if (s.starts_with("\xef\xbb\xbf"))
            s.remove_prefix(3);
        auto v = read();
        space();
        require(s.empty());
        return v;
    }
};
S text(B b) {
    return {reinterpret_cast<const char *>(b.data()), b.size()};
}
// Read just the manifest and the selected animation. No extraction to disk.
Str image_uri(B data) {
    Str out;
    if (data.size() >= 8 && data[0] == 137 && text(data.subspan(1, 3)) == "PNG")
        out = "data:image/png;base64,";
    else if (data.size() >= 2 && data[0] == 255 && data[1] == 216)
        out = "data:image/jpeg;base64,";
    else if (text(data).starts_with("RIFF") && data.size() >= 12 && text(data.subspan(8, 4)) == "WEBP")
        out = "data:image/webp;base64,";
    else
        return {};
    constexpr S abc = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    out.reserve(out.size() + 4 * ((data.size() + 2) / 3));
    for (size_t i = 0; i < data.size(); i += 3) {
        unsigned x = unsigned(data[i]) << 16;
        if (i + 1 < data.size())
            x += data[i + 1] << 8;
        if (i + 2 < data.size())
            x += data[i + 2];
        out += abc[x >> 18];
        out += abc[(x >> 12) & 63];
        out += i + 1 < data.size() ? abc[(x >> 6) & 63] : '=';
        out += i + 2 < data.size() ? abc[x & 63] : '=';
    }
    return out;
}
// Only exact members of the current in-memory package are eligible.
bool package_path(S path) {
    if(path.empty() || path.size()>1024 || path.find_first_of("\\:?#")!=S::npos ||
       path.find('\0')!=S::npos)return false;
    for(;;){
        auto slash=path.find('/');
        auto part=path.substr(0,slash);
        if(part.empty()||part=="."||part=="..")return false;
        if(slash==S::npos)return true;
        path.remove_prefix(slash+1);
    }
}
Value unpack(B b, unsigned& plays) {
    require(b.size() >= 22);
    auto pos = text(b).rfind("PK\5\6");
    require(pos != S::npos && pos + 22 + le(b, pos + 20, 2) == b.size());
    size_t at = le(b, pos + 16);
    unsigned count = le(b, pos + 10, 2);
    require(count && count <= 2048 && at + le(b, pos + 12) == pos);
    std::map<S, size_t> index;
    for (unsigned i = 0; i < count; i++) {
        require(le(b, at) == 0x02014b50);
        unsigned n = le(b, at + 28, 2);
        S name = text(slice(b, at + 46, n));
        require(name.size() <= 1024 && index.emplace(name, at).second);
        at += 46 + n + le(b, at + 30, 2) + le(b, at + 32, 2);
    }
    require(at == pos);
    auto read = [&](S name, unsigned limit) {
        auto it = index.find(name);
        require(it != index.end());
        auto p = it->second;
        auto size = le(b, p + 24), method = le(b, p + 10, 2);
        size_t off = le(b, p + 42);
        require(!(le(b, p + 8, 2) & 1) && size && size <= limit && (method == 0 || method == 8) &&
                le(b, off) == 0x04034b50 && le(b, off + 8, 2) == method);
        auto len = le(b, off + 26, 2);
        require(text(slice(b, off + 30, len)) == name);
        B v = slice(b, off + 30 + len + le(b, off + 28, 2), le(b, p + 20));
        require(method || v.size() == size);
        auto out = method ? deflate::inflate_raw(v, size) : V(v.begin(), v.end());
        require(crc(out) == le(b, p + 16));
        return out;
    };
    auto m = read("manifest.json", 262144);
    auto manifest = Parser{text(m)}.parse();
    auto id = manifest["initial"]["animation"].str;
    if(id.empty())id=manifest["activeAnimationId"].str;
    if (id.empty())
        id = manifest["animations"].at(0)["id"].str;
    require(!id.empty() && id.size() < 512 && id.find_first_of("/\\") == Str::npos);
    for(const auto& entry:manifest["animations"].list){
        if(entry["id"].str==id && entry["loop"].exists)
            plays=entry["loop"].n?0u:1u;
    }
    auto name = id + ".json";
    auto bytes = read(index.contains("a/" + name) ? "a/" + name : "animations/" + name, 8 << 20);
    auto root = Parser{text(bytes)}.parse();
    unsigned available = 8 << 20;
    if (root.fields.contains("assets"))
        for (auto &asset : root.fields.at("assets").list) {
            auto &filename = asset["p"].str;
            if(!package_path(filename))continue;
            auto& dir=asset["u"].str;
            if(dir.size()>1024)continue;
            for(const auto& prefix:{dir, Str("i/"), Str("images/"), Str()}){
                auto path=prefix+filename;
                if(!package_path(path)||!index.contains(path))continue;
                auto data = read(path, available);
                available -= unsigned(data.size());
                asset.fields.at("p").str = image_uri(data);
                break;
            }
        }
    return root;
}
Str num(double x) {
    require(std::abs(x) <= 1e7);
    char a[48];
    auto r = std::to_chars(a, a + 48, x, std::chars_format::general, 10);
    require(r.ec == std::errc{});
    return Str(a, r.ptr);
}
Str pair(double x, double y) {
    return num(x) + " " + num(y);
}
Str hex(double r, double g, double b) {
    Str s = "#";
    for (double n : {r, g, b}) {
        unsigned c = unsigned(std::clamp(n, 0., 1.) * 255 + .5);
        s += "0123456789abcdef"[c / 16];
        s += "0123456789abcdef"[c % 16];
    }
    return s;
}
struct Tween {
    const Value &a, &b;
    double t;
    const Value* spatial{};
    std::array<double,3> axes{};
    unsigned independent{};
    double blend(double x, double y) const { return std::lerp(x, y, t); }
    double get(size_t i = 0, double fallback = 0) const {
        auto get = [&](const Value &v) { return v.list.empty() ? v.val(fallback) : v.at(i).val(fallback); };
        return std::lerp(get(a),get(b),i&&i<=independent?axes[i-1]:t);
    }
};
double cubic(double t, double a, double b) {
    double u = 1 - t;
    return t * (3 * u * u * a + t * (3 * u * b + t));
}
Tween sample(const Value &prop, double t) {
    auto &k = prop["k"].exists ? prop["k"] : prop;
    if (!k.at(0)["t"].exists)
        return {k, k, 0};
    size_t loKey = 0, hiKey = k.list.size();
    while (loKey < hiKey) {
        auto mid = loKey + (hiKey - loKey) / 2;
        if (k.list[mid]["t"].n > t)
            hiKey = mid;
        else
            loKey = mid + 1;
    }
    size_t i = loKey ? loKey - 1 : 0;
    if (i && !k.at(i)["s"].exists)
        --i;
    auto &key = k.at(i);
    auto &next = k.at(i + 1);
    auto &a = key["s"];
    auto &b = next["s"].exists ? next["s"] : key["e"];
    if (!b.exists || !next.exists || key["h"].n || next["t"].n <= key["t"].n)
        return {a, a, 0};
    double f = std::clamp((t - key["t"].n) / (next["t"].n - key["t"].n), 0., 1.);
    Tween value{a,b,f,key["to"].exists&&key["ti"].exists?&key:nullptr};
    if (key["o"].exists && key["i"].exists && f>0 && f<1) {
        const auto &ox=key["o"]["x"],&oy=key["o"]["y"],&ix=key["i"]["x"],&iy=key["i"]["y"];
        auto eased=[&](unsigned i){
            auto at=[&](const Value& p){return i<p.list.size()?p.at(i).n:p.val();};
            const double x1=at(ox),x2=at(ix),y1=at(oy),y2=at(iy);
            if(i&&x1==ox.val()&&x2==ix.val()&&y1==oy.val()&&y2==iy.val())return value.t;
            double lo=0,hi=1;
            for(int j=0;j<15;++j){
                double x=(lo+hi)*.5;
                if(cubic(x,x1,x2)<f)lo=x;else hi=x;
            }
            return cubic((lo+hi)*.5,y1,y2);
        };
        value.t=eased(0);
        // Non-spatial vectors may carry independent temporal handles for
        // position, scale and colour. Spatial paths have one distance clock.
        if(!value.spatial){
            auto count=std::min({size_t(4),a.list.size(),b.list.size(),
                std::max({ox.list.size(),oy.list.size(),ix.list.size(),iy.list.size()})});
            for(unsigned i=1;i<count;++i)value.axes[value.independent++]=eased(i);
        }
    }
    return value;
}
struct Renderer {
    const Value &root;
    SvgAssets &resources;
    unsigned budget = 180000, serial = 0;
    Str svg;
    void charge(size_t n = 1) {
        require(n <= budget);
        budget -= unsigned(n);
    }
    void emit(S s) {
        require(s.size() + svg.size() <= 8 << 20);
        svg += s;
    }
    // Split spatial interpolation from temporal easing. Bodymovin stores
    // the two tangent vectors relative to their respective key positions.
    static void position(const Tween& p,double& x,double& y){
        if(!p.spatial || p.t<=0 || p.t>=1)return;
        const auto& out=(*p.spatial)["to"];
        const auto& in=(*p.spatial)["ti"];
        if(out.list.size()<2||in.list.size()<2)return;
        if(!(out.at(0).n||out.at(1).n||in.at(0).n||in.at(1).n))return;
        auto value=[&](unsigned i,double t){
            double a=p.a.at(i).n,b=p.b.at(i).n,u=1-t;
            return u*u*(u*a+3*t*(a+out.at(i).n))+t*t*(3*u*(b+in.at(i).n)+t*b);
        };
        // Invert arc length using a bounded chord table, then evaluate
        // the original cubic at that parameter, never a polyline vertex.
        constexpr unsigned steps=48;
        double distance[steps+1]{},px=value(0,0),py=value(1,0);
        for(unsigned j=1;j<=steps;++j){
            double f=double(j)/steps,cx=value(0,f),cy=value(1,f);
            distance[j]=distance[j-1]+std::hypot(cx-px,cy-py);
            px=cx;py=cy;
        }
        if(!distance[steps])return;
        auto target=distance[steps]*p.t;
        for(unsigned j=1;j<=steps;++j)if(distance[j]>=target&&distance[j]>distance[j-1]){
            double t=(j-1+(target-distance[j-1])/(distance[j]-distance[j-1]))/steps;
            x=value(0,t);y=value(1,t);return;
        }
    }
    Str transform(const Value &tr, double t, bool opacity = true, bool layer = false) {
        auto p = sample(tr["p"], t), a = sample(tr["a"], t), scale = sample(tr["s"], t);
        double x = p.get(), y = p.get(1);
        position(p,x,y);
        if (tr["p"]["s"].n) {
            x = sample(tr["p"]["x"], t).get();
            y = sample(tr["p"]["y"], t).get();
        }
        auto r = sample(tr["r"].exists ? tr["r"] : tr["rz"], t).get();
        double alpha = opacity ? sample(tr["o"], t).get(0, 100) : 100;
        Str shear;
        if(tr["sk"].exists){
            double skew=sample(tr["sk"],t).get();
            if(skew!=0){
                double axis=sample(tr["sa"],t).get();
                shear=" rotate("+num(-axis)+") skewX("+num(-skew)+") rotate("+num(axis)+")";
            }
        }
        return Str(layer && alpha<100?"<g data-isolate='1'":"<g")+" opacity='" + num(alpha * .01) + "' transform='translate(" + pair(x, y) + ") rotate(" + num(r) +
               ")"+shear+" scale(" + pair(scale.get(0, 100) * .01, scale.get(1, 100) * .01) + ") translate(" +
               pair(-a.get(), -a.get(1)) + ")'>";
    }
    Str path(Tween tween) {
        auto &a = tween.a.list.empty() ? tween.a : tween.a.at(0);
        auto &b = tween.b.list.empty() ? tween.b : tween.b.at(0);
        auto n = a["v"].list.size();
        if (!n)
            return {};
        charge(n);
        auto point = [&](size_t i, S offset) {
            auto coord = [&](const Value &v, size_t j) { return v["v"].at(i).at(j).n + v[offset].at(i).at(j).n; };
            auto c = [&](size_t j) {
                return n == b["v"].list.size() ? tween.blend(coord(a, j), coord(b, j)) : coord(a, j);
            };
            return pair(c(0), c(1));
        };
        Str d = "M" + point(0, "");
        for (size_t j = 1; j < n + (a["c"].n != 0); ++j)
            d += "C" + point(j - 1, "o") + " " + point(j % n, "i") + " " + point(j % n, "");
        if (a["c"].n)
            d += "Z";
        return d;
    }
    Str paint(const Value &v, double t) {
        if (v["g"].exists) {
            auto g = sample(v["g"]["k"], t), start = sample(v["s"], t), end = sample(v["e"], t);
            auto id = "grad" + num(++serial);
            bool radial = v["t"].n == 2;
            Str kind = radial ? "radialGradient" : "linearGradient";
            Str axes = radial ? "cx='" + num(start.get()) + "' cy='" + num(start.get(1)) + "' r='" +
                                    num(std::hypot(end.get() - start.get(), end.get(1) - start.get(1))) + "'"
                              : "x1='" + num(start.get()) + "' y1='" + num(start.get(1)) + "' x2='" +
                                    num(end.get()) + "' y2='" + num(end.get(1)) + "'";
            emit("<" + kind + " id='" + id + "' gradientUnits='userSpaceOnUse' " + axes + ">");
            double n = v["g"]["p"].n;
            require(n >= 1 && n <= 256);
            for (unsigned j = 0; j < n; ++j) {
                unsigned k = j * 4;
                emit("<stop offset='" + num(g.get(k)) + "' stop-color='" +
                     hex(g.get(k + 1), g.get(k + 2), g.get(k + 3)) + "'/>");
            }
            emit("</" + kind + ">");
            return "url(#" + id + ")";
        }
        auto c = sample(v["c"], t);
        return hex(c.get(), c.get(1), c.get(2));
    }
    void group(const Value &items, double t, unsigned depth, Str fill = "none", Str stroke = "none",
               double width = 1, double fa = 1, double sa = 1, size_t limit = SIZE_MAX) {
        require(depth <= 32);
        // A repeater owns the shapes preceding it in this group. Traverse a
        // bounded prefix so nested repeaters share immutable keyframe data.
        auto shapes=std::span(items.list).first(std::min(limit,items.list.size()));
        charge(shapes.size()+1);
        Str trim;
        for (auto &v : shapes)
            if (v["ty"].str == "tm" && !v["hd"].n) {
                double a = sample(v["s"], t).get(), b = sample(v["e"], t).get(0, 100);
                double count = std::min(100., std::abs(a - b));
                if (count <= 1e-6)
                    return;
                double shift = std::fmod(std::min(a, b) + sample(v["o"], t).get() * 100. / 360, 100.);
                if (count < 100)
                    trim = " pathLength='100' stroke-dasharray='" + pair(count, 100 - count) +
                           "' stroke-dashoffset='" + num(-shift) + "'";
            }
        bool transformed = false;
        for (auto &v : shapes)
            if (v["ty"].str == "tr") {
                emit(transform(v, t));
                transformed = true;
                break;
            }
        Str paths;
        bool even = false;
        auto flush = [&] {
            if (paths.empty())
                return;
            emit("<path d='" + paths + "' " + trim + " " + attrs(fill, stroke, width, fa, sa) +
                 (even ? " fill-rule='evenodd'" : "") + "/>");
            paths.clear();
        };
        for (auto it = shapes.rbegin(); it != shapes.rend(); ++it) {
            auto &v = *it;
            auto &ty = v["ty"].str;
            if (v["hd"].n)
                continue;
            if(ty=="rp"){
                flush();
                auto &tr=v["tr"];
                double copies=sample(v["c"],t).get(),offset=sample(v["o"],t).get();
                require(copies<=512 && std::abs(offset)<=4096);
                unsigned total=unsigned(std::ceil(std::max(0.,copies)));
                auto shift=sample(tr["p"],t),anchor=sample(tr["a"],t),scale=sample(tr["s"],t);
                double rotation=sample(tr["r"],t).get();
                double from=sample(tr["so"],t).get(0,100),to=sample(tr["eo"],t).get(0,100);
                charge(total);
                for(unsigned j=0;j<total;++j){
                    unsigned k=v["m"].n==2?j:total-1-j;
                    double step=offset+k;
                    auto axis=[&](unsigned a){
                        if(!step)return 1.;
                        double s=scale.get(a,100)*.01;
                        if(!s)return 0.;
                        return std::pow(s,step);
                    };
                    double opacity=std::lerp(from,to,total==1?0.:double(k)/(total-1));
                    opacity=std::clamp(opacity*.01,0.,1.)*std::min(1.,copies-k);
                    if(!opacity)continue;
                    emit("<g data-isolate='1' opacity='"+num(opacity)+"' transform='translate("+
                         pair(anchor.get()+shift.get()*step,anchor.get(1)+shift.get(1)*step)+
                         ") rotate("+num(rotation*step)+") scale("+pair(axis(0),axis(1))+
                         ") translate("+pair(-anchor.get(),-anchor.get(1))+")'>");
                    group(items,t,depth+1,fill,stroke,width,fa,sa,size_t(&v-shapes.data()));
                    emit("</g>");
                }
                break;
            }
            if (ty == "fl" || ty == "gf") {
                flush();
                fill = paint(v, t);
                fa = sample(v["o"], t).get(0, 100) * .01;
                even = v["r"].n == 2;
            } else if (ty == "st" || ty == "gs") {
                flush();
                stroke = paint(v, t);
                sa = sample(v["o"], t).get(0, 100) * .01;
                width = std::max(0., sample(v["w"], t).get());
            } else if (ty == "sh") {
                paths += path(sample(v["ks"], t));
            } else if (ty == "gr") {
                flush();
                group(v["it"], t, depth + 1, fill, stroke, width, fa, sa);
            } else if (ty == "el" || ty == "rc" || ty == "sr") {
                auto p = sample(v["p"], t), s = sample(v["s"], t);
                double x = p.get(), y = p.get(1), w = std::abs(s.get()), h = std::abs(s.get(1));
                Str shape;
                if (ty == "el")
                    shape = "<ellipse cx='" + num(x) + "' cy='" + num(y) + "' rx='" + num(w * .5) + "' ry='" +
                            num(h * .5) + "'";
                else if (ty == "rc")
                    shape = "<rect x='" + num(x - w * .5) + "' y='" + num(y - h * .5) + "' width='" + num(w) +
                            "' height='" + num(h) + "' rx='" + num(sample(v["r"], t).get()) + "'";
                else {
                    double n = std::floor(sample(v["pt"], t).get());
                    require(n >= 2 && n <= 4096);
                    bool star = v["sy"].n == 1;
                    if (star)
                        n *= 2;
                    charge(size_t(n));
                    shape = "<polygon points='";
                    for (unsigned j = 0; j < n; ++j) {
                        auto angle = (j * 360. / n + sample(v["r"], t).get() - 90) * std::numbers::pi / 180;
                        auto r = sample(v[star && j % 2 ? "ir" : "or"], t).get();
                        shape += pair(x + r * std::cos(angle), y + r * std::sin(angle)) + " ";
                    }
                    shape += "'";
                }
                emit(shape + trim + " " + attrs(fill, stroke, width, fa, sa) + "/>");
            }
        }
        flush();
        if (transformed)
            emit("</g>");
    }
    Str attrs(const Str &f, const Str &s, double w, double a, double b) {
        return "fill='" + f + "' stroke='" + s + "' stroke-width='" + num(w) + "' fill-opacity='" + num(a) +
               "' stroke-opacity='" + num(b) + "'";
    }
    void layers(const Value &layers, double t, unsigned depth = 0) {
        require(depth <= 16);
        charge(layers.list.size());
        std::map<double, const Value *> parents;
        for (auto &l : layers.list)
            parents[l["ind"].n] = &l;
        // Matte sources are rendered in composition coordinates, outside
        // the target's transform. They never become visible layers themselves.
        auto matte=[&](size_t i)->const Value*{
            const auto& target=layers.list[i];
            if(!target["tt"].n)return nullptr;
            if(target["tp"].exists){
                auto it=parents.find(target["tp"].n);
                return it==parents.end()?nullptr:it->second;
            }
            return i?&layers.list[i-1]:nullptr;
        };
        std::vector<bool> source(layers.list.size());
        for(size_t i=0;i<source.size();++i)
            if(auto m=matte(i))source[size_t(m-layers.list.data())]=true;
        auto drawLayer=[&](const Value& l){
            if (l["hd"].n || l["ty"].n == 3 || t < l["ip"].val(-1e9) || t >= l["op"].val(1e9))
                return;
            std::vector<const Value *> chain{&l};
            while (chain.back()->operator[]("parent").exists) {
                auto p = parents.find((*chain.back())["parent"].n);
                if (p == parents.end())
                    break;
                require(chain.size() < 32);
                chain.push_back(p->second);
            }
            for (auto p = chain.rbegin(); p != chain.rend(); ++p)
                emit(transform((**p)["ks"], t, *p == &l,true));
            unsigned groups=0;
            // Layer effects are translated into bounded local SVG primitives.
            auto& effects=l["ef"].list;
            charge(effects.size());
            Str filters;
            unsigned primitives=0;
            for(auto& effect:effects){
                if(!effect["en"].val(1))continue;
                auto param=[&](size_t i){return sample(effect["ef"].at(i)["v"],t);};
                if(effect["ty"].n==29||effect["mn"].str=="ADBE Gaussian Blur 2"){
                    auto radius=std::clamp(param(0).get()*.5,0.,64.);
                    if(radius==0)continue;
                    filters+="<feGaussianBlur stdDeviation='"+num(radius)+"'/>";
                }else if(effect["ty"].n==25||effect["mn"].str=="ADBE Drop Shadow"){
                    auto c=param(0);
                    double angle=param(2).get()*3.141592653589793/180,dist=param(3).get();
                    filters+="<feDropShadow dx='"+num(std::sin(angle)*dist)+"' dy='"+num(-std::cos(angle)*dist)+
                        "' flood-color='"+hex(c.get(),c.get(1),c.get(2))+"' flood-opacity='"+
                        num(std::clamp(param(1).get()/255.,0.,1.))+"' stdDeviation='"+
                        num(std::clamp(param(4).get()*.5,0.,64.))+"'/>";
                }else if(effect["ty"].n==23||effect["mn"].str=="ADBE Tritone"){
                    const auto high=param(0),mid=param(1),low=param(2);
                    const double blend=std::clamp(param(3).get()/100.,0.,1.);
                    if(blend==1)continue;
                    const Str original="tritone"+num(primitives);
                    if(blend>0){
                        filters+="<feColorMatrix type='saturate' values='1' result='"+original+"'/>";
                        primitives+=2;
                    }
                    filters+="<feColorMatrix type='saturate' values='0'/><feComponentTransfer>";
                    for(unsigned k=0;k<3;++k)
                        filters+=Str("<feFunc")+"RGB"[k]+" type='table' tableValues='"+num(low.get(k))+
                            " "+num(mid.get(k))+" "+num(high.get(k))+"'/>";
                    filters+="</feComponentTransfer>";
                    if(blend>0)filters+="<feComposite in2='"+original+"' operator='arithmetic' k2='"+
                        num(1-blend)+"' k3='"+num(blend)+"'/>";
                    ++primitives;
                }else if(effect["ty"].n==20||effect["mn"].str=="ADBE Tint"){
                    // Map Rec.709 luminance to the two selected colours.
                    // The effect amount interpolates with the input RGB.
                    auto dark=param(0),light=param(1);
                    const double mix=std::clamp(param(2).get(0,100)/100.,0.,1.);
                    if(!mix)continue;
                    constexpr double luma[]{.2126,.7152,.0722};
                    filters+="<feColorMatrix values='";
                    for(unsigned c=0;c<3;++c){
                        double base=dark.get(c);
                        double scale=(light.get(c,1)-base)*mix;
                        for(unsigned k=0;k<3;++k)filters+=num(scale*luma[k]+(k==c?1-mix:0))+" ";
                        filters+="0 "+num(base*mix)+" ";
                    }
                    filters+="0 0 0 1 0'/>";
                }else if(effect["ty"].n==21||effect["mn"].str=="ADBE Fill"){
                    const auto colour=param(2);
                    const auto alpha=std::clamp(param(6).get(0,1),0.,1.);
                    filters+="<feColorMatrix values='";
                    for(unsigned c=0;c<3;++c)filters+="0 0 0 0 "+num(colour.get(c))+" ";
                    filters+="0 0 0 "+num(alpha)+" 0'/>";
                }else continue;
                require(filters.size()<=32768&&++primitives<=16);
            }
            if(!filters.empty()){
                auto id="fx"+num(++serial);
                emit("<defs><filter id='"+id+"'>"+filters+"</filter></defs><g filter='url(#"+id+")'>");
                ++groups;
            }
            auto& masks=l["masksProperties"].list;
            charge(masks.size());
            Str content;
            const Str cover="M-65536 -65536H65536V65536H-65536Z";
            auto apply=[&](){
                if(content.empty())return;
                auto id="mask"+num(++serial);
                emit("<defs><mask id='"+id+"' mask-type='luminance'>"+content+"</mask></defs><g mask='url(#"+id+")'>");
                content.clear();
                require(++groups<=12);
            };
            for(auto& m:masks){
                const auto& mode=m["mode"].str;
                if(mode!="a"&&mode!="s"&&mode!="i")continue;
                auto d=path(sample(m["pt"],t));
                if(d.empty())continue;
                auto opacity=std::clamp(sample(m["o"],t).get(0,100)*.01,0.,1.);
                if(mode=="i")apply();
                if(mode=="s"&&content.empty())content="<path d='"+cover+"' fill='white'/>";
                content+="<path fill-rule='evenodd' fill='"+Str(mode=="s"?"black":"white")+
                    "' fill-opacity='"+num(opacity)+"' d='"+(m["inv"].n?cover:"")+d+"'/>";
                require(content.size()<=8u<<20);
            }
            apply();
            if (l["ty"].n == 4)
                group(l["shapes"], t, 0);
            else if (l["ty"].n == 2) {
                charge(root["assets"].list.size());
                for (auto &asset : root["assets"].list)
                    if (l["refId"].str == asset["id"].str) {
                        unsigned id = unsigned(&asset - root["assets"].list.data());
                        if (resources.encoded.contains(id))
                            emit("<image href='#raster" + std::to_string(id) + "'/>");
                        break;
                    }
            } else if (l["ty"].n == 5) {
                auto &keys = l["t"]["d"]["k"];
                charge(keys.list.size());
                auto key = &keys.at(0);
                for (auto &next : keys.list) {
                    if (next["t"].n > t)
                        break;
                    key = &next;
                }
                auto &text = (*key)["s"];
                auto &col = text["fc"];
                auto &str = text["t"].str;
                require(str.size() <= 4096);
                auto ink = hex(col.at(0).n, col.at(1).n, col.at(2).n);
                double size = text["s"].val(16), spacing = text["lh"].val(1.2 * size);
                auto align = text["j"].n == 1 ? "end" : text["j"].n == 2 ? "middle" : "start";
                auto& sc=text["sc"];
                Str attributes=" letter-spacing='"+num(text["tr"].n*size/1000)+"'";
                if(sc.list.size()>=3&&text["sw"].n>0)
                    attributes+=" stroke='"+hex(sc.at(0).n,sc.at(1).n,sc.at(2).n)+
                        "' stroke-width='"+num(text["sw"].n)+"'";
                Str line;
                unsigned row = 0;
                for (size_t j = 0; j <= str.size(); ++j) {
                    if (j == str.size() || str[j] == '\r' || str[j] == '\n') {
                        require(row < 256);
                        if (!line.empty())
                            emit("<text font-size='" + num(size) + "' y='" + num(row * spacing-text["ls"].n) +
                                 "' text-anchor='" + align + "' fill='" + ink + "'" + attributes + ">" + line + "</text>");
                        line.clear();
                        ++row;
                        if (j + 1 < str.size() && str[j] == '\r' && str[j+1] == '\n')
                            ++j;
                    } else if (str[j] == '&') line += "&amp;";
                    else if (str[j] == '<') line += "&lt;";
                    else if (str[j] == '>') line += "&gt;";
                    else line += str[j];
                }
            } else if (l["ty"].n == 0) {
                charge(root["assets"].list.size());
                for (auto &asset : root["assets"].list)
                    if (l["refId"].str == asset["id"].str) {
                        double scale = l["sr"].val(1);
                        require(std::abs(scale) >= .000001);
                        const double time=l["tm"].exists?sample(l["tm"],t).get()*root["fr"].n:
                            (t-l["st"].n)/scale;
                        this->layers(asset["layers"],time,depth+1);
                        break;
                    }
            } else if (l["ty"].n == 1) {
                auto &c = l["sc"].str;
                require(c.size() == 7 && c.front() == '#' &&
                        c.find_first_not_of("abcdefABCDEF0123456789", 1) == Str::npos);
                emit("<rect width='" + num(l["sw"].n) + "' height='" + num(l["sh"].n) + "' fill='" + c + "'/>");
            }
            for(unsigned i=0;i<groups;++i)emit("</g>");
            for (size_t j = 0; j < chain.size(); j++)
                emit("</g>");
        };
        for(size_t i=layers.list.size();i--;){
            const auto& target=layers.list[i];
            if(source[i]||target["td"].n||target["hd"].n||
               t<target["ip"].val(-1e9)||t>=target["op"].val(1e9))continue;
            auto paintLayer=[&](auto& recurse,size_t k,unsigned nesting)->void{
                auto m=matte(k);
                if(!m){drawLayer(layers.list[k]);return;}
                require(nesting<12);
                auto mode=layers.list[k]["tt"].n;
                require(mode==1||mode==2||mode==3||mode==4);
                auto id="track"+num(++serial);
                emit("<defs><mask id='"+id+"' mask-type='"+(mode<=2?"alpha":"luminance")+
                     "' data-invert='"+((mode==2||mode==4)?"1":"0")+"'>");
                recurse(recurse,size_t(m-layers.list.data()),nesting+1);
                emit("</mask></defs><g mask='url(#"+id+")'>");
                drawLayer(layers.list[k]);
                emit("</g>");
            };
            paintLayer(paintLayer,i,0);
        }
    }
    void commands(double t) {
        emit("<svg width='" + num(root["w"].n) + "' height='" + num(root["h"].n) + "'>");
        layers(root["layers"], t);
        emit("</svg>");
    }
    Image raster(unsigned edge) {
        Image im;
        read_svg({reinterpret_cast<const uint8_t *>(svg.data()), svg.size()}, &im, edge, 0, nullptr, &resources);
        return im;
    }
};
} // namespace
// With no keyframes or nested clocks, visibility boundaries are the only
// times a layer can change. Unknown time-bearing nodes disable this shortcut.
static bool constant_properties(const Value& v){
    if(v.fields.contains("t") || v.fields.contains("tm"))return false;
    for(auto& field:v.fields)if(!constant_properties(field.second))return false;
    return std::all_of(v.list.begin(),v.list.end(),constant_properties);
}
Scene lottie(B b, S kind) {
    require(kind == "dotLottie" || b.size() <= (8u << 20));
    unsigned plays=0;
    auto doc = std::make_shared<Value>(kind == "dotLottie" ? unpack(b,plays) : Parser{text(b)}.parse());
    auto &v = *doc;
    double w = v["w"].n, h = v["h"].n, start = v["ip"].n, n = v["op"].n - start, fps = v["fr"].n;
    bool visual = false;
    for (auto &layer : v["layers"].list)
        if (layer["ty"].n != 2 && layer["ty"].n != 3)
            visual = true;
    for (auto &a : v["assets"].list)
        if (a["p"].str.starts_with("data:image/"))
            visual = true;
    require(visual);
    require(w >= 1 && h >= 1 && w <= 16384 && h <= 16384 && w * h <= 16777216 && n > 0 && n <= 200000 && fps >= 1 &&
            fps <= 240 && !v["layers"].list.empty());
    Scene s{{kind, unsigned(std::ceil(w)), unsigned(std::ceil(h))}, unsigned(std::ceil(n))};
    s.plays=plays;
    s.framesPerSecond=fps;
    s.delay = [fps](unsigned i) {
        return unsigned(std::round((i + 1) * 1000. / fps) - std::round(i * 1000. / fps));
    };
    auto resources = std::make_shared<SvgAssets>();
    // Isolate translucent layers, while structural transform groups stay cheap.
    resources->lottie = true;
    if (doc->fields.contains("assets")) {
        auto &assets = doc->fields.at("assets").list;
        for (unsigned i = 0; i < assets.size(); ++i)
            if (assets[i]["p"].str.starts_with("data:image/"))
                resources->encoded.emplace(i, std::move(assets[i].fields.at("p").str));
    }
    s.draw = [doc, start, resources](unsigned i, unsigned edge) {
        Renderer frame{*doc,*resources};
        frame.commands(start+i);
        return frame.raster(edge);
    };
    if(s.frames>1){
        std::vector<double> changes;
        bool holds=constant_properties(v["layers"]);
        for(const auto& l:v["layers"].list){
            if(!holds || l["ty"].n==0 || l["refId"].exists){holds=false;break;}
            changes.push_back(l["ip"].val(-1e9));
            changes.push_back(l["op"].val(1e9));
        }
        if(holds)std::sort(changes.begin(),changes.end());
        s.present=[doc,start,resources,last=Str{},holds,changes=std::move(changes),
                   previous=std::ptrdiff_t(-1)](unsigned i, Image& output) mutable {
            if(holds){
                auto interval=std::upper_bound(changes.begin(),changes.end(),start+i)-changes.begin();
                if(interval==previous && !output.pixels.empty())return false;
                Renderer frame{*doc,*resources};
                frame.commands(start+i);
                output=frame.raster(0);
                previous=interval;
                return true;
            }
            Renderer frame{*doc,*resources};
            frame.commands(start+i);
            // Embedded resources are immutable for this composition. Compare
            // the exact commands (no digest collisions), commit only after
            // successful rasterisation and signal held frames to the viewer.
            if(!output.pixels.empty() && frame.svg==last)return false;
            output=frame.raster(0);
            if(frame.svg.capacity()<=256u*1024)last=std::move(frame.svg);
            else last.clear();
            return true;
        };
    }
    return s;
}
#include "svga.inc"
} // namespace cpv::scene
