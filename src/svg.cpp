#include "read_number.hpp"
#include "svg.hpp"
#include "deflate.hpp"
#include "png.hpp"
#include "jpeg.hpp"
#include "webp_alpha.hpp"
#include <algorithm>
#include <bit>
#include <array>
#include <charconv>
#include <cmath>
#include <cstring>
#include <numbers>
#include <optional>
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
    auto [end, err] = ::cpv::read_number(s.data(), s.data() + s.size(), v);
    need(err == std::errc{} && std::isfinite(v) && std::abs(v) <= 1e7);
    s.remove_prefix(end - s.data());
    trim(s, " ,\r\n\t");
    return v;
}
double length(S s, double fallback = 0) {
    if (s.empty())
        return fallback;
    double v = number(s);
    if(s=="em")return v*16;
    if(s=="ex")return v*8;
    if(s=="pc"||s=="rem")return v*16;
    if(s=="Q"||s=="q")return v*96/101.6;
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
    std::optional<std::array<double,2>> animatedDash;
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
        s=clean(s);
        if (s=="none") return;
        while (!s.empty()) {
            auto cmd = clean(until(s, "("));
            auto args = until(s, ")");
            auto argument=[&](S kind){
                double v=number(args);
                if(kind=="angle"){
                    if(take(args,"turn"))v*=360;
                    else if(take(args,"grad"))v*=.9;
                    else if(take(args,"rad"))v*=180/pi;
                    else take(args,"deg");
                } else if(kind=="length")take(args,"px");
                else if(kind=="scale"&&take(args,"%"))v/=100;
                trim(args," ,\n\t\r");
                return v;
            };
            if (cmd=="translate" || cmd=="translateX" || cmd=="translateY"){
                double t=argument("length");
                append({1,0,0,1,cmd=="translateY"?0:t,cmd=="translateY"?t:
                    cmd=="translate"&&!args.empty()?argument("length"):0});
            } else if(cmd=="scale" || cmd=="scaleX" || cmd=="scaleY"){
                double t=argument("scale");
                append({cmd=="scaleY"?1:t,0,0,cmd=="scaleX"?1:
                    cmd=="scale"&&!args.empty()?argument("scale"):t});
            } else if(cmd=="skewX" || cmd=="skewY" || cmd=="skew"){
                double t=std::tan(argument("angle")*pi/180);
                append({1,cmd=="skewY"?t:cmd=="skew"&&!args.empty()?std::tan(argument("angle")*pi/180):0,
                        cmd=="skewY"?0:t,1});
            } else if (cmd == "matrix")
                append({number(args), number(args), number(args), number(args), number(args), number(args)});
            else if (cmd == "rotate" || cmd=="rotateZ") {
                double angle = argument("angle") * pi / 180, u = 0, v = 0;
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
    // CSS colour keywords and function names are ASCII case insensitive.
    std::array<char,128> folded;
    if(!s.starts_with("#") && s.size()<=folded.size()){
        for(size_t i=0;i<s.size();++i)folded[i]=(s[i]>='A'&&s[i]<='Z')?char(s[i]+32):s[i];
        s={folded.data(),s.size()};
    }
    if (s == "none" || s == "transparent")
        return {};
    unsigned rgb = 0, alpha = 255;
    if (take(s, "#")) {
        need(s.size() == 3 || s.size() == 4 || s.size() == 6 || s.size() == 8);
        auto [end, err] = ::cpv::read_number(s.data(), s.data() + s.size(), rgb, 16);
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
    } else if(take(s,"hsl(")||take(s,"hsla(")){
        double h=number(s);
        if(take(s,"turn"))h*=360;
        else if(take(s,"rad"))h*=180/pi;
        else if(take(s,"grad"))h*=.9;
        else take(s,"deg");
        auto percent=[&]{
            double v=number(s);need(take(s,"%"));trim(s," ,\t\r\n");
            return std::clamp(v*.01,0.,1.);
        };
        const auto sat=percent(),light=percent();
        if(!s.starts_with(")")){
            take(s,"/");
            double a=number(s);
            if(take(s,"%"))a*=.01;
            alpha=unsigned(std::clamp(a,0.,1.)*255+.5);
        }
        need(clean(s)==")");
        h=std::fmod(h,360.);
        if(h<0)h+=360;
        for(double phase:{0.,8.,4.}){
            const auto k=std::fmod(phase+h/30.,12.);
            const auto c=light-sat*std::min(light,1-light)*std::clamp(std::min(k-3,9-k),-1.,1.);
            rgb=rgb*256+unsigned(std::clamp(c,0.,1.)*255+.5);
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
        if (take(s, "/") || rgba) {
            trim(s);
            auto v = number(s);
            if (take(s, "%"))
                v /= 100;
            alpha = unsigned(std::clamp(v, 0., 1.) * 255 + .5);
        }
        need(s == ")");
    } else {
        static constexpr std::pair<S, unsigned> names[] = {
            {"black", 0},          {"white", 0xffffff},  {"red", 0xff0000},    {"blue", 255},
            {"green", 0x008000},   {"lime", 0x00ff00},   {"cyan", 0xffff},     {"aqua", 0xffff},
            {"magenta", 0xff00ff}, {"yellow", 0xffff00}, {"gray", 0x808080},   {"grey", 0x808080},
            {"purple", 0x800080},  {"orange", 0xffa500}, {"silver", 0xc0c0c0}, {"navy", 128},
            {"chocolate",0xd2691e},{"olivedrab",0x6b8e23},{"beige",0xf5f5dc},{"tomato",0xff6347},
            {"dodgerblue",0x1e90ff},{"darkorange",0xff8c00},{"turquoise",0x40e0d0},{"darkred",0x8b0000},
            {"gold",0xffd700},{"crimson",0xdc143c},{"deeppink",0xff1493},{"lightblue",0xadd8e6},
            {"skyblue",0x87ceeb},{"cornflowerblue",0x6495ed},{"royalblue",0x4169e1},{"steelblue",0x4682b4},
            {"rebeccapurple",0x663399},{"darkblue",0x8b},{"lightgray",0xd3d3d3},{"lightgrey",0xd3d3d3},
            {"darkgray",0xa9a9a9},{"darkgrey",0xa9a9a9},{"darkgreen",0x6400},{"lightgreen",0x90ee90},
            {"brown",0xa52a2a},{"pink",0xffc0cb},{"violet",0xee82ee},{"yellowgreen",0x9acd32},
            {"salmon",0xfa8072},{"orangered",0xff4500},{"indigo",0x4b0082},{"coral",0xff7f50},
            {"teal", 0x8080},      {"maroon", 0x800000}, {"olive", 0x808000},  {"fuchsia", 0xff00ff},
            {"aliceblue",0xf0f8ff},{"antiquewhite",0xfaebd7},{"aquamarine",0x7fffd4},
            {"azure",0xf0ffff},{"bisque",0xffe4c4},{"blanchedalmond",0xffebcd},
            {"blueviolet",0x8a2be2},{"burlywood",0xdeb887},{"cadetblue",0x5f9ea0},
            {"chartreuse",0x7fff00},{"cornsilk",0xfff8dc},{"darkcyan",0x008b8b},
            {"darkgoldenrod",0xb8860b},{"darkkhaki",0xbdb76b},{"darkmagenta",0x8b008b},
            {"darkolivegreen",0x556b2f},{"darkorchid",0x9932cc},{"darksalmon",0xe9967a},
            {"darkseagreen",0x8fbc8f},{"darkslateblue",0x483d8b},{"darkslategray",0x2f4f4f},
            {"darkslategrey",0x2f4f4f},{"darkturquoise",0x00ced1},{"darkviolet",0x9400d3},
            {"deepskyblue",0x00bfff},{"dimgray",0x696969},{"dimgrey",0x696969},
            {"firebrick",0xb22222},{"floralwhite",0xfffaf0},{"forestgreen",0x228b22},
            {"gainsboro",0xdcdcdc},{"ghostwhite",0xf8f8ff},{"goldenrod",0xdaa520},
            {"greenyellow",0xadff2f},{"honeydew",0xf0fff0},{"hotpink",0xff69b4},
            {"indianred",0xcd5c5c},{"ivory",0xfffff0},{"khaki",0xf0e68c},
            {"lavender",0xe6e6fa},{"lavenderblush",0xfff0f5},{"lawngreen",0x7cfc00},
            {"lemonchiffon",0xfffacd},{"lightcoral",0xf08080},{"lightcyan",0xe0ffff},
            {"lightgoldenrodyellow",0xfafad2},{"lightpink",0xffb6c1},{"lightsalmon",0xffa07a},
            {"lightseagreen",0x20b2aa},{"lightskyblue",0x87cefa},{"lightslategray",0x778899},
            {"lightslategrey",0x778899},{"lightsteelblue",0xb0c4de},{"lightyellow",0xffffe0},
            {"limegreen",0x32cd32},{"linen",0xfaf0e6},{"mediumaquamarine",0x66cdaa},
            {"mediumblue",0x0000cd},{"mediumorchid",0xba55d3},{"mediumpurple",0x9370db},
            {"mediumseagreen",0x3cb371},{"mediumslateblue",0x7b68ee},{"mediumspringgreen",0x00fa9a},
            {"mediumturquoise",0x48d1cc},{"mediumvioletred",0xc71585},{"midnightblue",0x191970},
            {"mintcream",0xf5fffa},{"mistyrose",0xffe4e1},{"moccasin",0xffe4b5},
            {"navajowhite",0xffdead},{"oldlace",0xfdf5e6},{"orchid",0xda70d6},
            {"palegoldenrod",0xeee8aa},{"palegreen",0x98fb98},{"paleturquoise",0xafeeee},
            {"palevioletred",0xdb7093},{"papayawhip",0xffefd5},{"peachpuff",0xffdab9},
            {"peru",0xcd853f},{"plum",0xdda0dd},{"powderblue",0xb0e0e6},
            {"rosybrown",0xbc8f8f},{"saddlebrown",0x8b4513},{"sandybrown",0xf4a460},
            {"seagreen",0x2e8b57},{"seashell",0xfff5ee},{"sienna",0xa0522d},
            {"slateblue",0x6a5acd},{"slategray",0x708090},{"slategrey",0x708090},
            {"snow",0xfffafa},{"springgreen",0x00ff7f},{"tan",0xd2b48c},
            {"thistle",0xd8bfd8},{"wheat",0xf5deb3},{"whitesmoke",0xf5f5f5}};
        auto it = std::find_if(std::begin(names), std::end(names), [&](auto pair) { return pair.first == s; });
        need(it != std::end(names));
        rgb = it->second;
    }
    return {rgb & 255, (rgb >> 8) & 255, rgb >> 16, alpha};
}
// SVG paint servers are local to this document. Keep coordinates in gradient
// space until the shape's bounds and viewBox transform are known.
struct Gradient {
    bool radial{}, user{}, triangle{};
    double inner{};
    Point start{}, end{}, focus{};
    S spread;
    Matrix transform;
    Image tile;
    std::vector<std::pair<double,Color>> stops;
    S ink;
    static double fraction(S s){
        auto v=number(s);
        if(take(s,"%"))v/=100;
        need(s.empty());
        return v;
    }
    Gradient(const Attributes& a,bool circle,double width,double height):radial(circle){
        ink=a.get("color","black");
        auto units=a.get("gradientUnits","objectBoundingBox");
        user=units=="userSpaceOnUse";
        triangle=user&&!circle&&a.get("data-cpv-triangle")=="1";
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
            inner=pos("fr","0",std::hypot(width,height)/std::sqrt(2.));
            need(inner>=0);
            double span=end.x-inner;
            if (delta.norm() >= span && span > 0)
                focus = start + delta * (.999999 * span / delta.norm());
        }else{
            start={pos("x1","0%",width),pos("y1","0%",height)};
            end={pos("x2","100%",width),pos("y2","0%",height)};
        }
    }
    void stop(const Attributes& a,bool dense=false){
        need(stops.size()<(dense?512u:256u));
        auto paint=a.get("stop-color","black");
        if(paint=="currentColor"||paint=="currentcolor")paint=a.get("color",ink);
        auto c=color(paint=="currentColor"||paint=="currentcolor"?S("black"):paint);
        c[3]=unsigned(c[3]*std::clamp(fraction(a.get("stop-opacity","1")),0.,1.)+.5);
        auto t=std::clamp(fraction(a.get("offset","0")),stops.empty()?0.:stops.back().first,1.);
        stops.emplace_back(t,c);
    }
    Color sample(Point p)const{
        if(tile.width){
            auto x=std::min(tile.width-1,unsigned((p.x-std::floor(p.x))*tile.width));
            auto y=std::min(tile.height-1,unsigned((p.y-std::floor(p.y))*tile.height));
            auto q=tile.pixels.data()+4*(y*tile.width+x);
            return {q[0],q[1],q[2],q[3]};
        }
        // The EMF importer maps a triangle to (0,0), (1,0), (0,1)
        // in paint space. Interpolate at the same sample as the path fill.
        if(triangle&&stops.size()==3){
            Color c{};
            double x=std::clamp(p.x,0.,1.),y=std::clamp(p.y,0.,1.-x);
            for(unsigned k=0;k<4;++k)
                c[k]=unsigned(stops[0].second[k]*(1-x-y)+stops[1].second[k]*x+stops[2].second[k]*y+.5);
            return c;
        }
        const auto v=p-start,axis=end-start;
        double t=1;
        if(radial){
            if (end.x > inner) {
                auto offset = focus - start, ray = p - focus;
                double dot = offset.x * ray.x + offset.y * ray.y;
                double span=end.x-inner;
                dot-=inner*span;
                double k = span * span - offset.x * offset.x - offset.y * offset.y;
                need(k > 0);
                double distance=ray.x * ray.x + ray.y * ray.y-inner*inner;
                t = distance<=0 ? 0 : (dot + std::sqrt(dot * dot + k * distance)) / k;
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
// Axis-aligned page clips use the same 4x4 sample grid as Canvas::paint.
// A table cell or text row must not allocate a full-page alpha surface.
struct Clip {
    std::vector<Byte> mask;
    unsigned width{};
    int left{}, top{}, right{}, bottom{};
    Byte operator[](size_t i) const {
        if (!width) return mask[i];
        int x = int(i % width) * 4, y = int(i / width) * 4;
        int w = std::max(0, std::min(x+4,right) - std::max(x,left));
        int h = std::max(0, std::min(y+4,bottom) - std::max(y,top));
        return Byte((255*w*h+8)/16);
    }
};
using Variables=std::shared_ptr<const std::map<S,S>>;
Variables resolve(Attributes& a,Variables inherited){
    std::shared_ptr<std::map<S,S>> local;
    for(auto [k,v]:a.entries)if(k.starts_with("--")){
        if(!local){
            local=std::make_shared<std::map<S,S>>();
            if(inherited)*local=*inherited;
        }
        (*local)[k]=v;
        need(local->size()<=128);
    }
    if(local)inherited=std::move(local);
    // Only complete property values. All views refer to the original
    // document and no expansion allocates or constructs a resource URL.
    for(auto& [key,value]:a.entries){
        if(key.starts_with("--") || !value.starts_with("var("))continue;
        S v=value;
        for(unsigned depth=0;take(v,"var(");++depth){
            need(depth<16 && v.ends_with(")"));
            v.remove_suffix(1);
            auto split=v.find(',');
            auto k=clean(v.substr(0,split));
            need(k.starts_with("--"));
            auto fallback=split==S::npos?S{}:clean(v.substr(split+1));
            v=inherited && inherited->contains(k)?inherited->at(k):fallback;
        }
        value=v;
    }
    return inherited;
}
struct Style {
    Variables variables;
    S fill_id,stroke_id;
    std::shared_ptr<const Clip> clip;
    Matrix matrix;
    Color fill{0, 0, 0, 255}, stroke{}, ink{0, 0, 0, 255};
    double width = 1, opacity = 1, fill_alpha = 1, stroke_alpha = 1;
    double dash{},gap{},offset{},pathLength{};
    // Cumulative boundaries for alternating print and CAD stroke patterns.
    std::vector<double> dashEnds;
    S fontWeight,fontStyle,fontFamily,anchor,markerStart,markerEnd,markerMid;
    double fontSize=16,tracking=0,wordGap=0,baselineShift=0;
    S baselineMode,textCase,decoration;
    double stretch=1;
    bool smallCaps=false;
    S nodeId,classes;
    bool even = false, hidden = false, normalized = false, undisplayed = false;
    std::optional<Color> contextStroke,contextFill;
    void set(const Attributes &a) {
        matrix.transform(a.get("transform"));
        fontWeight=a.get("font-weight",fontWeight);fontStyle=a.get("font-style",fontStyle);
        fontFamily=a.get("font-family",fontFamily);anchor=a.get("text-anchor",anchor);
        decoration=a.get("text-decoration-line",a.get("text-decoration",decoration));
        auto fs=a.get("font-size");
        if(!fs.empty()) {
            if(fs=="small")fontSize=13;
            else if(fs=="large")fontSize=18;
            else if(fs=="medium")fontSize=16;
            else if(fs.ends_with("%"))fontSize*=Gradient::fraction(fs);
            else if(fs.ends_with("em"))fontSize*=length(fs)/16;
            else fontSize=length(fs);
            need(fontSize>=0&&fontSize<=4096);
        }
        auto distance=[&](S val,double current){
            if(val.empty()||val=="inherit")return current;
            if(val=="normal"||val=="baseline")return 0.;
            if(val.ends_with("%"))return fontSize*Gradient::fraction(val);
            if(val.ends_with("em")||val.ends_with("ex"))return length(val)*fontSize/16;
            return length(val);
        };
        if(auto width=a.get("font-stretch");!width.empty()&&width!="inherit"){
            static constexpr S names[]={"ultra-condensed","extra-condensed","condensed","semi-condensed",
                "normal","semi-expanded","expanded","extra-expanded","ultra-expanded"};
            constexpr double values[]={.5,.625,.75,.875,1,1.125,1.25,1.5,2};
            if(width.ends_with("%"))stretch=std::clamp(Gradient::fraction(width),.01,10.);
            else for(unsigned i=0;i<9;++i)if(width==names[i])stretch=values[i];
        }
        auto caps=a.get("font-variant-caps",a.get("font-variant"));
        if(!caps.empty()&&caps!="inherit")smallCaps=caps=="small-caps";
        tracking=distance(a.get("letter-spacing"),tracking);
        wordGap=distance(a.get("word-spacing"),wordGap);
        baselineMode=a.get("alignment-baseline",a.get("dominant-baseline",baselineMode));
        textCase=a.get("text-transform",textCase);
        auto shift=a.get("baseline-shift");
        baselineShift=shift=="super"?fontSize*.4:shift=="sub"?-fontSize*.2:distance(shift,baselineShift);
        markerStart=a.get("marker-start",a.get("marker",markerStart));
        markerMid=a.get("marker-mid",a.get("marker",markerMid));
        markerEnd=a.get("marker-end",a.get("marker",markerEnd));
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
            }else if(v=="context-stroke" && contextStroke)target=*contextStroke;
            else if(v=="context-fill" && contextFill)target=*contextFill;
            else target = v == "currentColor" ? ink : color(v);
        };
        paint("fill", fill,fill_id);
        paint("stroke", stroke,stroke_id);
        pathLength=a.value("pathLength");
        if(pathLength>0)need(pathLength>=1e-7);
        width = a.value("stroke-width", width);
        need(width >= 0);
        opacity *= std::clamp(a.value("opacity", 1), 0., 1.);
        fill_alpha = std::clamp(a.value("fill-opacity", fill_alpha), 0., 1.);
        stroke_alpha = std::clamp(a.value("stroke-opacity", stroke_alpha), 0., 1.);
        even = a.get("fill-rule", even ? "evenodd" : "nonzero") == "evenodd";
        // Visibility can be restored by a descendant. Display suppression
        // removes the entire subtree, including locally referenced symbols.
        undisplayed |= a.get("display")=="none";
        auto visibility=a.get("visibility");
        if(visibility=="visible")hidden=false;
        hidden |= undisplayed || visibility=="hidden" || visibility=="collapse";
        if(a.animatedDash){
            dashEnds.clear();dash=(*a.animatedDash)[0];gap=(*a.animatedDash)[1];
            offset=a.value("stroke-dashoffset");
        }else if(auto pattern=a.get("stroke-dasharray","none");pattern!="none"){
            dashEnds.clear();
            dash=number(pattern);
            gap=pattern.empty()?dash:number(pattern);
            need(dash>=0&&gap>=0);
            if(!pattern.empty()){
                dashEnds={dash,dash+gap};
                while(!pattern.empty()){
                    double item=number(pattern);
                    need(item>=0&&dashEnds.size()<32);
                    dashEnds.push_back(dashEnds.back()+item);
                }
                auto n=dashEnds.size();
                if(n%2){
                    double length=dashEnds.back();
                    dashEnds.reserve(2*n);
                    for(size_t i=0;i<n;++i)dashEnds.push_back(length+dashEnds[i]);
                }
                gap=dashEnds.back()-dash;
            }
            need(dash+gap>=.01);
            offset=a.value("stroke-dashoffset");
        }
    }
};
using Line = std::vector<Point>;
using Paths = std::vector<Line>;
} // namespace
struct SvgAssets::Cache {
    struct Entry {
        Matrix matrix;
        Paths paths;
        unsigned cost;
    };
    std::map<std::string,Entry,std::less<>> curves;
    size_t bytes{};
};
namespace {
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
    // The scale controls curve subdivision. Reuse only for translations
    // at identical scale and charge the original vertex budget on every hit.
    void cached(S commands,SvgAssets& owner){
        if(commands.empty()||commands.size()>262144){path(commands);return;}
        if(!owner.geometry)owner.geometry=std::make_shared<SvgAssets::Cache>();
        auto& cache=*owner.geometry;
        auto it=cache.curves.find(commands);
        if(it!=cache.curves.end()){
            auto& hit=it->second;
            auto& m=hit.matrix;
            if(m.a==matrix.a&&m.b==matrix.b&&m.c==matrix.c&&m.d==matrix.d){
                need(budget>=hit.cost);
                budget-=hit.cost;
                paths=hit.paths;
                Point delta{matrix.e-m.e,matrix.f-m.f};
                for(auto& line:paths)for(auto& v:line){
                    v=v+delta;
                    need(std::abs(v.x)<=1e9&&std::abs(v.y)<=1e9);
                }
                return;
            }
        }
        unsigned before=budget;
        path(commands);
        unsigned cost=before-budget;
        size_t bytes=commands.size()+cost*sizeof(Point)+paths.size()*sizeof(Line)+160;
        if(bytes>1024*1024)return;
        if(cache.bytes+bytes>4*1024*1024||cache.curves.size()>=4096){
            cache.curves.clear();
            cache.bytes=0;
        }
        cache.curves.insert_or_assign(std::string(commands),SvgAssets::Cache::Entry{matrix,paths,cost});
        cache.bytes+=bytes;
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
// Device-space bounds of pixels written into an isolated layer.
struct Painted {
    unsigned x0=~0u,y0=~0u,x1=0,y1=0;
    void include(unsigned l,unsigned t,unsigned r,unsigned b){
        x0=std::min(x0,l);y0=std::min(y0,t);
        x1=std::max(x1,r);y1=std::max(y1,b);
    }
};
struct Canvas {
    Image &im;
    std::map<S,Gradient> gradients;
    double viewWidth{},viewHeight{};
    std::uint64_t remaining = 160000000;
    Painted painted{};
    void charge(std::uint64_t n) {
        need(n <= remaining);
        remaining -= n;
    }
    void paint(const Paths &paths, Color c, double opacity, bool even, S id,const Matrix& matrix,
               const Clip* clip=nullptr,std::vector<Byte>* mask=nullptr) {
        if (!c[3] || opacity <= 0 || std::abs(matrix.a*matrix.d-matrix.b*matrix.c)<=1e-18)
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
            need(entry!=gradients.end()&&(!entry->second.stops.empty()||entry->second.tile.width));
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
            // Animated transforms can collapse to a line or a point. In that
            // frame the paint covers no area. Other layers remain visible.
            if(std::abs(m.a*m.d-m.b*m.c)<=1e-18)return;
            mapping=inverse(m);
        }
        int x0 = int(std::floor(std::max(0., left))), x1 = int(std::ceil(std::min(double(im.width), right)));
        int y0 = int(std::floor(std::max(0., top))), y1 = int(std::ceil(std::min(double(im.height), bottom)));
        if (y0 >= y1 || x0 >= x1)
            return;
        if(!mask)painted.include(x0,y0,x1,y1);
        // Long dashed strokes can have thousands of disjoint short edges.
        // The sweep visits each input once and tests only active edges per
        // row. Account for sorting and those tests under the same work cap.
        const bool sweep=edges.size()>=24&&y1-y0>8;
        if(sweep)
            charge(std::uint64_t(y1-y0)*(x1-x0)+edges.size()*(4+std::bit_width(edges.size())));
        else charge(std::uint64_t(y1-y0)*(edges.size()*4+x1-x0));
        // Page backgrounds and solid rectangular masks often cover the
        // entire tile. Only take the fast path for full subpixel coverage.
        if (edges.size() == 2 && !gradient && !clip && c[3] == 255 && opacity == 1 && left <= x0 && right >= x1 &&
            top <= y0 && bottom >= y1) {
            auto a = edges[0], b = edges[1];
            if (a.a.x == a.b.x && b.a.x == b.b.x && a.a.y == b.b.y && a.b.y == b.a.y && std::min(a.a.x, b.a.x) <= x0 &&
                std::max(a.a.x, b.a.x) >= x1 && std::min(a.a.y, a.b.y) <= y0 && std::max(a.a.y, a.b.y) >= y1) {
                auto first = im.pixels.data() + 4 * (size_t(y0) * im.width + x0);
                for (int y = y0; y < y1; y++) {
                    auto index = size_t(y) * im.width + x0;
                    if (mask)
                        std::memset(mask->data() + index, 255, x1 - x0);
                    else if (y > y0)
                        std::memcpy(im.pixels.data() + 4 * index, first, size_t(x1 - x0) * 4);
                    else if (c[0] == 255 && c[1] == 255 && c[2] == 255)
                        std::memset(first, 255, size_t(x1 - x0) * 4);
                    else
                        for (int x = 0; x < x1 - x0; x++)
                            for (int k = 0; k < 4; k++)
                                first[4 * x + k] = Byte(c[k]);
                }
                return;
            }
        }
        // Paper, table rules and glyph runs often land on fractional pixel
        // boundaries at thumbnail scale. Quantise their two vertical edges
        // exactly as the four-by-four winding scan does. Blend only the rim.
        if(edges.size()==2 && !gradient && !clip && !mask && c[3]==255 && opacity==1){
            auto a=edges[0],b=edges[1];
            if(a.a.x==a.b.x && b.a.x==b.b.x && a.a.y==b.b.y && a.b.y==b.a.y){
                auto sub=[](double v,int lo,int hi){
                    return int(std::ceil(4*std::clamp(v,double(lo),double(hi))-.5));
                };
                int l=sub(std::min(a.a.x,b.a.x),x0,x1),r=sub(std::max(a.a.x,b.a.x),x0,x1);
                int t=sub(std::min(a.a.y,a.b.y),y0,y1),bottomEdge=sub(std::max(a.a.y,a.b.y),y0,y1);
                if(l>=r||t>=bottomEdge)return;
                const Byte color[4]={Byte(c[0]),Byte(c[1]),Byte(c[2]),255};
                for(int y=t/4;y<((bottomEdge+3)/4);++y){
                    int h=std::min(bottomEdge,4*y+4)-std::max(t,4*y);
                    auto row=im.pixels.data()+size_t(y)*im.width*4;
                    auto blend=[&](int x){
                        unsigned n=unsigned(h*(std::min(r,4*x+4)-std::max(l,4*x)));
                        unsigned alpha=(255*n+8)/16;
                        auto dst=row+4*x;
                        unsigned tail=dst[3]*(255-alpha),sum=alpha*255+tail;
                        for(unsigned k=0;k<3;++k)
                            dst[k]=Byte((c[k]*alpha*255+dst[k]*tail+sum/2)/sum);
                        dst[3]=Byte((sum+127)/255);
                    };
                    int begin=(l+3)/4,end=r/4;
                    if(h!=4 || begin>=end){
                        for(int x=l/4;x<(r+3)/4;++x)blend(x);
                    }else{
                        if(l%4)blend(l/4);
                        if(r%4)blend(end);
                        if(c[0]==255 && c[1]==255 && c[2]==255)
                            std::memset(row+4*begin,255,4*(end-begin));
                        else for(int x=begin;x<end;++x)std::memcpy(row+4*x,color,4);
                    }
                }
                return;
            }
        }
        // Test each edge against the scanline once for all four subrows.
        std::array<std::vector<std::pair<double, int>>, 4> rows;
        std::vector<unsigned> coverage(x1 - x0);
        // For long paths use an active edge list. Keep original endpoints
        // for identical subpixel intersections and winding at shared vertices.
        std::vector<Edge> active;
        if(sweep){
            std::sort(edges.begin(),edges.end(),[](const Edge& a,const Edge& b){
                return std::min(a.a.y,a.b.y)<std::min(b.a.y,b.b.y);
            });
        }
        size_t first=0;
        for (int y = y0; y < y1; ++y) {
            if(sweep){
                std::erase_if(active,[&](const Edge& e){return std::max(e.a.y,e.b.y)<=y;});
                while(first<edges.size()&&std::min(edges[first].a.y,edges[first].b.y)<y+1){
                    auto e=edges[first++];
                    if(std::max(e.a.y,e.b.y)>y)active.push_back(e);
                }
                if(active.empty())continue;
                charge(4*active.size());
            }
            std::fill(coverage.begin(), coverage.end(), 0u);
            for (auto &row : rows)
                row.clear();
            for (auto [a, b] : (sweep?active:edges)) {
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
            int firstPixel=x1,lastPixel=x0;
            for (auto &crossings : rows) {
                std::sort(crossings.begin(), crossings.end());
                int previous = 4 * x0, winding = 0;
                for (auto [x, delta] : crossings) {
                    int end = int(std::ceil(4 * std::clamp(x, double(x0), double(x1)) - .5));
                    if (even ? (winding % 2 != 0) : winding != 0) {
                        // Only the two ends can have fractional coverage.
                        int start = previous;
                        firstPixel=std::min(firstPixel,start/4);
                        lastPixel=std::max(lastPixel,(end+3)/4);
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
            if(firstPixel>=lastPixel)continue;
            auto dst = im.pixels.data() + 4 * (std::size_t(y) * im.width + firstPixel);
            double px=firstPixel+.5;
            const bool solid=!gradient && !mask && !clip && opacity==1 && c[3]==255;
            const Byte packed[4]={Byte(c[0]),Byte(c[1]),Byte(c[2]),255};
            for(int x=firstPixel;x<lastPixel;++x){
                unsigned n=coverage[x-x0];
                if(solid && n==16){
                    std::memcpy(dst,packed,4);
                    dst+=4;++px;continue;
                }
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
        double pathScale=scale;
        if(style.pathLength>0 && style.dash+style.gap>0){
            double total=0;
            for(auto& line:g.paths)for(size_t j=1;j<line.size();++j)total+=(line[j]-line[j-1]).norm();
            pathScale=total/style.pathLength;
        }
        for (auto &path : g.paths){
            double position=style.offset*pathScale;
            for (std::size_t i = 1; i < path.size(); ++i) {
                Point a = path[i - 1], b = path[i], d = b - a;
                if (d.norm() < 1e-8)
                    continue;
                Point n = Point{-d.y, d.x} * (radius / d.norm());
                auto dash=style.dash*pathScale;
                auto period=(style.dash+style.gap)*pathScale;
                if(period<1e-6)outline.push_back({a+n,b+n,b-n,a-n});
                else{
                    auto len=d.norm();
                    for(double t=0;t<len;){
                        charge(1);
                        auto phase=std::fmod(position+t,period);
                        if(phase<0)phase+=period;
                        bool paint=phase<dash;
                        double boundary=paint?dash:period;
                        if(!style.dashEnds.empty()){
                            auto& ends=style.dashEnds;
                            auto it=std::upper_bound(ends.begin(),ends.end(),phase/pathScale);
                            paint=it!=ends.end()&&(it-ends.begin())%2==0;
                            boundary=it!=ends.end()?*it*pathScale:period;
                        }
                        auto next=std::min(len,t+std::max(1e-7,boundary-phase));
                        need(next>t&&outline.size()<200000);
                        if(paint){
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
bool motion_tag(S tag){
    return tag=="animate"||tag=="animateTransform"||tag=="animateMotion"||tag=="animateColor"||tag=="set";
}
bool container_tag(S tag){return tag=="g"||tag=="svg"||tag=="a";}
// Motion paths are fragment references into the current XML document.
// Parse the same content when indexing group motion and visiting its tag.
S motionBody(S& input,S kind){
    trim(input);
    S ref;
    if(kind=="animateMotion"&&take(input,"<mpath")){
        bool leaf{};
        auto path=attributes(input,leaf);
        ref=path.get("href",path.get("xlink:href"));
        need(ref.starts_with("#"));
        trim(input);
        if(!leaf){need(take(input,"</mpath>"));trim(input);}
    }
    need(take(input,"</")&&name(input)==kind&&take(input,">"));
    return ref;
}
struct Definitions {
    std::map<S, S> nodes;
    struct Cue{S begin,dur,repeat;};
    std::map<S,Cue> cues;
    std::map<const char*,std::vector<S>> groupMotion;
    explicit Definitions(S input,bool dense=false) {
        if (input.find("<use") == S::npos && input.find("<clipPath") == S::npos &&
            input.find("<mask") == S::npos && input.find("<filter") == S::npos &&
            input.find("<defs")==S::npos && input.find("<pattern")==S::npos &&
            input.find("<marker")==S::npos && input.find("href=")==S::npos &&
            input.find("<animate")==S::npos && input.find("<set ")==S::npos)
            return;
        struct Open {
            S tag, id, start;
        };
        std::vector<Open> stack;
        unsigned count = 0, stops = 0;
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
            if(dense&&input.starts_with("stop "))need(++stops<=131072);
            else need(++count <= 32000);
            if (take(input, "/")) {
                need(!stack.empty() && name(input) == stack.back().tag);
                trim(input);
                need(take(input, ">"));
            } else {
                auto tag = name(input);
                bool leaf = false;
                auto a = attributes(input, leaf);
                need(stack.size() < 64 && tag != "script" && tag != "foreignObject");
                if(motion_tag(tag)&&!a.get("id").empty())
                    cues.try_emplace(a.get("id"),Cue{a.get("begin","0"),a.get("dur"),a.get("repeatCount","1")});
                stack.push_back({tag, a.get("id"), start});
                if (!leaf)
                    continue;
            }
            auto [tag, id, xml] = stack.back();
            stack.pop_back();
            // Group animations affect earlier siblings even when the author
            // places them after the last shape in the group.
            if(motion_tag(tag)&&!stack.empty()&&container_tag(stack.back().tag)){
                auto& list=groupMotion[stack.back().start.data()];
                need(list.size()<16);
                list.push_back(xml.substr(0,xml.size()-input.size()));
            }
            if (!id.empty()) {
                need(id.size() <= 256 && nodes.size() < 8192);
                auto definition=xml.substr(0,xml.size()-input.size());
                // Krita exports clipPath elements whose descendant also has
                // the same local ID. Index the enclosing definition.
                if(dense&&tag=="clipPath")nodes.insert_or_assign(id,definition);
                else nodes.try_emplace(id,definition);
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
void composite(std::span<Byte> dst,std::span<const Byte> src,double opacity=1.) {
    // A layer often occupies only a fraction of the viewport. Fold its
    // opacity into source-over so empty spans never need a second write.
    const auto blend=[&](size_t i){
        unsigned a=src[i+3];
        if(!a)return;
        if(opacity!=1.){
            a=Byte(a*opacity+.5);
            if(!a)return;
        }
        if(a==255 || dst[i+3]==0){
            std::copy_n(src.data()+i,3,dst.data()+i);
            dst[i+3]=Byte(a);
            return;
        }
        const unsigned t=dst[i+3]*(255-a),sum=a*255+t;
        for(unsigned k=0;k<3;++k)
            dst[i+k]=Byte((src[i+k]*a*255+dst[i+k]*t+sum/2)/sum);
        dst[i+3]=Byte((sum+127)/255);
    };
    size_t i=0;
    for(;i+32<=src.size();i+=32){
        std::uint64_t words[4];
        std::memcpy(words,src.data()+i,sizeof words);
        if(words[0]|words[1]|words[2]|words[3])
            for(size_t k=i;k<i+32;k+=4)blend(k);
    }
    for(;i<src.size();i+=4)blend(i);
}
S local_effect(Canvas &canvas,const Definitions &defs,S ref,S tag,Attributes &a){
    need(take(ref,"url(") && ref.ends_with(")"));
    auto id=clean(ref.substr(0,ref.size()-1));
    if(id.size()>1&&(id.front()==39||id.front()==34)&&id.back()==id.front())
        id=id.substr(1,id.size()-2);
    need(id.starts_with("#"));
    auto xml=defs.find(id);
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
// A pattern tile is rasterized once per paint at the effective output scale.
// Keep the outer document's geometry and allocation limits for reuse.
void prepare_tile(Canvas& canvas,const Definitions& defs,const Geometry& g,const Style& style,S id){
    const auto& m0=style.matrix;
    if(id.empty()||canvas.gradients.contains(id)||std::abs(m0.a*m0.d-m0.b*m0.c)<=1e-18)return;
    auto it=defs.nodes.find(id);
    if(it==defs.nodes.end())return;
    if(it->second.starts_with("<solidColor")){
        Attributes a;
        local_effect(canvas,defs,std::string("url(#")+std::string(id)+")","solidColor",a);
        need(canvas.gradients.size()<1024);
        auto& g=canvas.gradients.try_emplace(id,Attributes{},false,1.,1.).first->second;
        auto c=color(a.get("solid-color","black"));
        c[3]=unsigned(c[3]*std::clamp(Gradient::fraction(a.get("solid-opacity","1")),0.,1.)+.5);
        g.stops.emplace_back(0,c);
        return;
    }
    if(!it->second.starts_with("<pattern"))return;
    Attributes a;
    auto xml=local_effect(canvas,defs,std::string("url(#")+std::string(id)+")","pattern",a);
    auto ref=a.get("href",a.get("xlink:href"));
    for(unsigned depth=0;!ref.empty();++depth){
        need(depth<12&&ref.starts_with("#"));
        Attributes base;
        auto content=local_effect(canvas,defs,std::string("url(")+std::string(ref)+")","pattern",base);
        if(clean(xml).empty())xml=content;
        for(auto [key,value]:base.entries)
            if(key!="id"&&key!="href"&&key!="xlink:href"&&a.get(key).empty())a.add(key,value);
        ref=base.get("href",base.get("xlink:href"));
    }
    need(!xml.empty()&&xml.find("<pattern")==S::npos);
    // An inherited bitmap tile may contain one embedded, bounded raster.
    // Never resolve an external document or render a nested paint server.
    if(auto image=xml.find("<image");image!=S::npos){
        need(xml.find("<image",image+1)==S::npos&&xml.find("<use")==S::npos&&xml.size()<=4u*1024*1024);
        canvas.charge(16u*1024*1024);
    }
    auto object=a.get("patternUnits","objectBoundingBox")=="objectBoundingBox";
    auto content=a.get("patternContentUnits")=="objectBoundingBox";
    double x0=0,y0=0,w=1,h=1;
    if(object||content){
        auto back=inverse(style.matrix);
        double right=-1e10,bottom=-1e10;x0=y0=1e10;
        for(auto& line:g.paths)for(auto p:line){
            auto v=back(p);
            x0=std::min(x0,v.x);y0=std::min(y0,v.y);
            right=std::max(right,v.x);bottom=std::max(bottom,v.y);
        }
        w=right-x0;h=bottom-y0;need(w>0&&h>0);
    }
    auto coord=[&](S key,double size,double span){
        auto v=a.get(key,"0");
        return object?Gradient::fraction(v)*size:v.ends_with("%")?Gradient::fraction(v)*span:length(v);
    };
    double x=coord("x",w,canvas.viewWidth)+(object?x0:0),y=coord("y",h,canvas.viewHeight)+(object?y0:0);
    double tw=coord("width",w,canvas.viewWidth),th=coord("height",h,canvas.viewHeight);
    need(tw>0&&th>0);
    Matrix m;
    m.transform(a.get("patternTransform"));
    m.append({tw,0,0,th,x,y});
    auto effective=style.matrix;effective.append(m);
    auto width=unsigned(std::clamp(std::ceil(std::hypot(effective.a,effective.b)),1.,2048.));
    auto height=unsigned(std::clamp(std::ceil(std::hypot(effective.c,effective.d)),1.,2048.));
    canvas.charge(uint64_t(width)*height*16+4096);
    auto box=a.get("viewBox");
    if(content){tw/=w;th/=h;x=y=0;}
    if(!box.empty()){
        x=number(box);y=number(box);tw=number(box);th=number(box);need(box.empty());
    }
    using std::to_string;
    std::string tile="<svg width='"+to_string(width)+"' height='"+to_string(height)+
        "' preserveAspectRatio='none' viewBox='"+to_string(x)+" "+to_string(y)+" "+
        to_string(tw)+" "+to_string(th)+"'>"+std::string(xml)+"</svg>";
    auto [p,ok]=canvas.gradients.try_emplace(id,Attributes{},false,1.,1.);
    need(ok);
    p->second.user=true;p->second.transform=m;
    read_svg({reinterpret_cast<const Byte*>(tile.data()),tile.size()},&p->second.tile,0);
}
void markers(Canvas& canvas,const Definitions& defs,const Geometry& g,const Style& style,unsigned& vertices){
    if(style.markerStart.empty()&&style.markerMid.empty()&&style.markerEnd.empty())return;
    auto render=[&](S ref,Point p,Point tangent,bool start){
        if(ref.empty()||ref=="none")return;
        Attributes a;
        auto xml=local_effect(canvas,defs,ref,"marker",a);
        Style marker;
        marker.clip=style.clip;marker.opacity=style.opacity;
        auto orient=a.get("orient","0");
        auto r=orient=="auto"||orient=="auto-start-reverse"?std::atan2(tangent.y,tangent.x):length(orient)*pi/180;
        if(start&&orient=="auto-start-reverse")r+=pi;
        auto& m=style.matrix;
        auto scale=std::sqrt(std::abs(m.a*m.d-m.b*m.c))*(a.get("markerUnits")=="userSpaceOnUse"?1:style.width);
        auto view=a.get("viewBox");
        if(!view.empty()){
            number(view);number(view);auto w=number(view),h=number(view);need(w>0&&h>0);
            scale*=std::min(a.value("markerWidth",3)/w,a.value("markerHeight",3)/h);
        }
        double c=std::cos(r)*scale,s=std::sin(r)*scale;
        marker.matrix={c,s,-s,c,p.x,p.y};
        marker.matrix.append({1,0,0,1,-a.value("refX"),-a.value("refY")});
        marker.contextStroke=style.stroke;marker.contextFill=style.fill;
        marker.set(a);
        for(trim(xml);!xml.empty();trim(xml)){
            need(take(xml,"<"));S tag=name(xml);
            bool leaf=false;auto attrs=attributes(xml,leaf);attrs.style();
            auto child=marker;
            child.set(attrs);
            Geometry geom{child.matrix,{},vertices};
            geom.shape(tag,attrs);
            canvas.draw(geom,child);
            if(!leaf){trim(xml);need(take(xml,"</")&&name(xml)==tag&&take(xml,">"));}
        }
    };
    for(auto& path:g.paths)if(path.size()>=2){
        render(style.markerStart,path.front(),path[1]-path[0],true);
        for(size_t i=1;i+1<path.size();++i)render(style.markerMid,path[i],path[i+1]-path[i-1],false);
        render(style.markerEnd,path.back(),path.back()-path[path.size()-2],false);
    }
}

void blur_axis(Surface &pixels,unsigned w,Region area,bool vertical,double sigma){
    if(sigma<.01)return;
    need(sigma<=4096);
    const unsigned stride=vertical?w:1, count=vertical?area.h:area.w, lanes=vertical?area.w:area.h;
    auto first=pixels.data()+4*(size_t(area.y)*w+area.x);
    std::vector<Byte> line(4*count);
    // Three separable box passes, choosing the two nearest odd widths
    // to match the requested Gaussian variance.
    const int r=int((std::sqrt(4*sigma*sigma+1)-1)/2);
    const int larger=int(std::round(1.5*(sigma*sigma/(r+1)-r)));
    for(int pass=0;pass<3;++pass){
        const int radius=r+(pass<larger);
        if(!radius)continue;
        for(unsigned lane=0;lane<lanes;++lane){
            auto p=first+4*lane*(vertical?1:w);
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
// CSS filter functions operate on the previous result in declaration order.
// Blur uses the same alpha-aware passes as the SVG filter primitive.
void css_filters(Canvas &canvas,S ref,Matrix m){
    auto& im=canvas.im;
    auto& p=im.pixels;
    need(p.size()<=64u*1024*1024);
    for(unsigned n=0;!ref.empty();++n){
        need(n<16);
        auto op=clean(until(ref,"("));
        auto arg=clean(until(ref,")"));
        trim(ref);
        if(op=="blur"){
            const auto r=length(arg,0);
            need(r>=0);
            Region all{0,0,int(im.width),int(im.height)};
            canvas.charge(6ull*all.w*all.h);
            blur_axis(p,im.width,all,false,r*std::hypot(m.a,m.c));
            blur_axis(p,im.width,all,true,r*std::hypot(m.b,m.d));
            continue;
        }
        double v=arg.empty()?1:number(arg);
        if(take(arg,"%"))v*=.01;
        need(v>=0&&arg.empty());
        canvas.charge(p.size()/4);
        auto rounded=[](double c){return Byte(std::clamp(c,0.,255.)+.5);};
        if(op=="grayscale"||op=="saturate"||op=="sepia"){
            if(op!="saturate")v=std::min(1.,v);
            for(size_t j=0;j<p.size();j+=4){
                double b=p[j],g=p[j+1],r=p[j+2];
                if(op=="sepia"){
                    p[j]=rounded(b+v*(.272*r+.534*g+.131*b-b));
                    p[j+1]=rounded(g+v*(.349*r+.686*g+.168*b-g));
                    p[j+2]=rounded(r+v*(.393*r+.769*g+.189*b-r));
                }else{
                    const double y=.2126*r+.7152*g+.0722*b;
                    const double a=op=="grayscale"?v:1-v;
                    for(unsigned k=0;k<3;++k)p[j+k]=rounded(p[j+k]+a*(y-p[j+k]));
                }
            }
            continue;
        }
        const bool alpha=op=="opacity";
        need(alpha||op=="invert"||op=="brightness"||op=="contrast");
        if(alpha||op=="invert")v=std::min(v,1.);
        double mul=op=="invert"?1-2*v:v;
        double bias=op=="invert"?255*v:op=="contrast"?127.5*(1-v):0;
        std::array<Byte,256> lut{};
        for(unsigned i=0;i<256;++i)lut[i]=rounded(i*mul+bias);
        for(size_t j=0;j<p.size();j+=4){
            if(alpha)p[j+3]=lut[p[j+3]];
            else for(unsigned k=0;k<3;++k)p[j+k]=lut[p[j+k]];
        }
    }
}
void filter_layer(Canvas &canvas,const Definitions &defs,S ref,Matrix m,const Surface& background,bool lottie) {
    if(!ref.starts_with("url("))return css_filters(canvas,ref,m);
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
        if(id=="BackgroundImage")return background;
        if((id=="SourceAlpha"||id=="BackgroundAlpha") && !saved.contains(id)){
            need((saved.size()+1)*size<=96*1024*1024);
            const auto& maskSource=id=="SourceAlpha"?source:background;
            auto &alpha=saved[id];
            alpha.resize(size);
            for(size_t i=3;i<size;i+=4)alpha[i]=maskSource[i];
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
        if(tag=="desc"||tag=="title"){
            if(!leaf)until(xml,tag=="desc"?"</desc>":"</title>");
            continue;
        }
        canvas.charge(pixels*2);
        Surface result=input(a.get("in"));
        const bool shadow=tag=="feDropShadow";
        if(shadow||tag=="feGaussianBlur"){
            auto deviation=a.get("stdDeviation",shadow?"2":"0");
            double x=number(deviation),y=deviation.empty()?x:number(deviation);
            need(x>=0 && y>=0 && deviation.empty() && a.get("edgeMode","none")=="none");
            const double sx=std::hypot(m.a*x,m.c*y),sy=std::hypot(m.b*x,m.d*y);
            need(sx<=4096 && sy<=4096);
            Region area{0,0,int(w),int(h)};
            if(lottie && count==1 && a.get("in").empty()){
                // The first local blur reads only the original layer. Each
                // of its three passes reaches at most ceil(sigma) pixels.
                // Include that halo before clipping to the canvas.
                const int dx=3*int(std::ceil(sx)),dy=3*int(std::ceil(sy));
                area.x=std::max(0,bounds.x-dx);
                area.y=std::max(0,bounds.y-dy);
                area.w=std::min(int(w),bounds.x+bounds.w+dx)-area.x;
                area.h=std::min(int(h),bounds.y+bounds.h+dy)-area.y;
                if(!bounds.w || !bounds.h)area={};
            }
            canvas.charge(6ull*area.w*area.h);
            if(area.w && area.h){
                blur_axis(result,w,area,false,sx);
                blur_axis(result,w,area,true,sy);
            }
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
        }else if(tag=="feDisplacementMap"){
            auto channel=[](S id){
                auto k=S("BGRA").find(id);
                need(id.size()==1&&k<4);
                return k;
            };
            const auto xc=channel(a.get("xChannelSelector","A"));
            const auto yc=channel(a.get("yChannelSelector","A"));
            const auto& map=input(a.get("in2"));
            const double scale=a.value("scale");
            if(scale!=0){
                // Read the displacement from straight channels. Interpolate
                // premultiplied samples so transparent edges have no matte.
                canvas.charge(pixels*8);
                Surface moved(size);
                for(unsigned y=0;y<h;++y)for(unsigned x=0;x<w;++x){
                    auto j=4*(y*w+x);
                    double u=scale*(map[j+xc]/255.-.5),v=scale*(map[j+yc]/255.-.5);
                    double sx=x+m.a*u+m.c*v,sy=y+m.b*u+m.d*v;
                    if(sx<=-1||sx>=w||sy<=-1||sy>=h)continue;
                    int ix=int(std::floor(sx)),iy=int(std::floor(sy));
                    double dx=sx-ix,dy=sy-iy,alpha=0,rgb[3]{};
                    for(int row=0;row<=1;++row)for(int col=0;col<=1;++col){
                        if(unsigned(ix+col)>=w||unsigned(iy+row)>=h)continue;
                        auto i=4*((iy+row)*w+(ix+col));
                        double weight=(row?dy:1-dy)*(col?dx:1-dx)*result[i+3];
                        alpha+=weight;
                        for(unsigned k=0;k<3;++k)rgb[k]+=weight*result[i+k];
                    }
                    if(alpha>0){
                        moved[j+3]=Byte(alpha+.5);
                        for(unsigned k=0;k<3;++k)moved[j+k]=Byte(rgb[k]/alpha+.5);
                    }
                }
                result.swap(moved);
            }
        }else if(tag=="feSpecularLighting"||tag=="feDiffuseLighting"){
            const bool spec=tag=="feSpecularLighting";
            const double exponent=a.value("specularExponent",1);
            const double gain=a.value(spec?"specularConstant":"diffuseConstant",1);
            need(!leaf&&exponent>=1&&exponent<=128&&gain>=0&&a.get("kernelUnitLength").empty());
            const auto light=color(a.get("lighting-color","white"));
            trim(xml);need(take(xml,"<"));
            auto kind=name(xml);
            bool simple=false;
            auto lamp=attributes(xml,simple);
            if(!simple){trim(xml);need(take(xml,"</")&&name(xml)==kind);trim(xml);need(take(xml,">"));}
            const bool point=kind=="fePointLight";
            need(point||kind=="feDistantLight");
            const double scale=std::sqrt(std::abs(m.a*m.d-m.b*m.c));
            const double height=a.value("surfaceScale",1)*scale/255.;
            const Point position=m({lamp.value("x"),lamp.value("y")});
            const auto z=lamp.value("z")*scale;
            const double az=lamp.value("azimuth")*pi/180,el=lamp.value("elevation")*pi/180;
            const double lx=std::cos(az)*std::cos(el),ly=std::sin(az)*std::cos(el),lz=std::sin(el);
            canvas.charge(pixels*12);
            const auto& src=input(a.get("in"));
            // Sobel slopes from alpha. At a border only the available
            // neighbours contribute and the one-sided stencil is rescaled.
            auto sample=[&](unsigned x,unsigned y){return int(src[4*(size_t(y)*w+x)+3]);};
            for(unsigned y=0;y<h;++y){
                const unsigned t=y?y-1:y,b=std::min(h-1,y+1);
                for(unsigned x=0;x<w;++x){
                    const unsigned l=x?x-1:x,r=std::min(w-1,x+1);
                    const int tl=sample(l,t),tr=sample(r,t),bl=sample(l,b),br=sample(r,b);
                    const int left=sample(l,y),right=sample(r,y),top=sample(x,t),bottom=sample(x,b);
                    const double nx=height*(2*(left-right)+(t!=y?tl-tr:0)+(b!=y?bl-br:0))*
                                    2/(2+b-t)/std::max(1u,r-l);
                    const double ny=height*(2*(top-bottom)+(l!=x?tl-bl:0)+(r!=x?tr-br:0))*
                                    2/(2+r-l)/std::max(1u,b-t);
                    double dx=lx,dy=ly,dz=lz;
                    if(point){
                        dx=position.x-(x+.5);dy=position.y-(y+.5);dz=z-height*sample(x,y);
                        if(spec)dz+=std::sqrt(dx*dx+dy*dy+dz*dz);
                    }else if(spec)dz+=1;
                    const auto norm=std::sqrt((nx*nx+ny*ny+1)*(dx*dx+dy*dy+dz*dz));
                    const double dot=norm>0?std::clamp((nx*dx+ny*dy+dz)/norm,0.,1.):0;
                    const double intensity=gain*(spec?std::pow(dot,exponent):dot);
                    auto* out=result.data()+4*(size_t(y)*w+x);
                    for(unsigned j=0;j<3;++j)out[j]=Byte(std::min(255.,light[j]*intensity)+.5);
                    out[3]=spec?std::max({out[0],out[1],out[2]}):255;
                }
            }
        }else if(tag=="feConvolveMatrix"){
            auto order=a.get("order","3");
            double nx=number(order),ny=order.empty()?nx:number(order);
            need(order.empty() && nx>=1 && nx<=15 && ny>=1 && ny<=15 && nx==int(nx) && ny==int(ny));
            int cols=int(nx),rows=int(ny);
            double tx=a.value("targetX",cols/2),ty=a.value("targetY",rows/2);
            need(tx>=0 && tx<cols && tx==int(tx) && ty>=0 && ty<rows && ty==int(ty));
            auto mode=a.get("edgeMode","duplicate");
            need(mode=="duplicate" || mode=="none" || mode=="wrap");
            bool preserve=a.get("preserveAlpha","false")=="true";
            auto coefficients=a.get("kernelMatrix");
            std::array<double,225> kernel{};
            double sum=0;
            for(int k=cols*rows-1;k>=0;--k){
                kernel[k]=number(coefficients);
                sum+=kernel[k];
            }
            double divisor=a.value("divisor",sum==0?1:sum),bias=a.value("bias")*255;
            need(coefficients.empty() && std::abs(divisor)>1.e-12 && a.get("kernelUnitLength").empty());
            canvas.charge(pixels*cols*rows);
            Surface dest(size);
            auto coord=[&](int v,int n){
                if(mode=="wrap")return (v%n+n)%n;
                return std::clamp(v,0,n-1);
            };
            auto roundByte=[](double v){return Byte(std::clamp(v+.5,0.,255.));};
            for(int y=0;y<int(h);++y)for(int x=0;x<int(w);++x){
                double sums[4]{};
                for(int j=0;j<rows;++j)for(int k=0;k<cols;++k){
                    int u=x+k-int(tx),v=y+j-int(ty);
                    if(mode=="none" && (unsigned(u)>=w || unsigned(v)>=h))continue;
                    auto src=result.data()+4*(size_t(coord(v,int(h)))*w+coord(u,int(w)));
                    double weight=kernel[j*cols+k];
                    sums[3]+=weight*src[3];
                    if(!preserve)weight*=src[3]/255.;
                    for(unsigned c=0;c<3;++c)sums[c]+=weight*src[c];
                }
                size_t off=4*(size_t(y)*w+x);
                double alpha=preserve?result[off+3]:std::clamp(sums[3]/divisor+bias,0.,255.);
                dest[off+3]=roundByte(alpha);
                if(dest[off+3])for(unsigned c=0;c<3;++c)
                    dest[off+c]=roundByte(sums[c]/divisor*(preserve?1.:255./alpha)+bias);
            }
            result.swap(dest);
        }else if(tag=="feColorMatrix"){
            std::array<double,20> mat{};
            auto values=a.get("values");
            auto type=a.get("type","matrix");
            if(type=="matrix"){
                if(values.empty())mat[0]=mat[6]=mat[12]=mat[18]=1;
                else for(auto &v:mat)v=number(values);
            }else if(type=="hueRotate"){
                const double angle=(values.empty()?0:number(values))*pi/180;
                const auto c=std::cos(angle),sn=std::sin(angle);
                constexpr double grey[]={.213,.715,.072};
                constexpr double cross[3][3]={{-.213,-.715,.928},{.143,.140,-.283},{-.787,.715,.072}};
                for(unsigned i=0;i<3;++i)
                    for(unsigned j=0;j<3;++j)mat[5*i+j]=(1-c)*grey[j]+(i==j?c:0)+sn*cross[i][j];
                mat[18]=1;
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
        }else if(tag=="feComponentTransfer"){
            for(unsigned k=0;!leaf&&k<4;++k){
                trim(xml);
                if(!take(xml,"<feFunc"))break;
                need(!xml.empty());
                auto index=S("BGRA").find(xml.front());need(index<4);
                xml.remove_prefix(1);
                bool simple=false;
                auto f=attributes(xml,simple);need(simple);
                auto type=f.get("type","identity");
                std::vector<double> table;
                auto values=f.get("tableValues");
                while(!values.empty()){need(table.size()<256);table.push_back(number(values));}
                std::array<Byte,256> lut;
                for(unsigned j=0;j<256;++j){
                    double x=j/255.;
                    if(type=="linear")x=x*f.value("slope",1)+f.value("intercept");
                    else if(type=="gamma"){
                        auto exponent=f.value("exponent",1);need(exponent>=0);
                        x=f.value("amplitude",1)*std::pow(x,exponent)+f.value("offset");
                    }else if(type=="table"||type=="discrete"){
                        need(!table.empty());
                        auto u=x*(table.size()-(type=="table"?1:0));
                        auto i=std::min(size_t(u),table.size()-1);
                        x=type=="table"?std::lerp(table[i],table[std::min(i+1,table.size()-1)],u-i):table[i];
                    }else need(type=="identity");
                    lut[j]=Byte(std::clamp(x*255+.5,0.,255.));
                }
                for(size_t j=index;j<size;j+=4)result[j]=lut[result[j]];
            }
        }else if(tag=="feMorphology"){
            S radii=a.get("radius","0"),op=a.get("operator","erode");
            double x=number(radii),y=radii.empty()?x:number(radii);
            need(x>=0&&y>=0&&radii.empty()&&(op=="erode"||op=="dilate"));
            bool high=op=="dilate";
            // Separable sliding extrema in premultiplied space. Keep the
            // products at 16 bits through both passes, even for low alpha.
            auto rx=unsigned(std::min(double(w),std::round(std::hypot(m.a*x,m.c*y))));
            auto ry=unsigned(std::min(double(h),std::round(std::hypot(m.b*x,m.d*y))));
            if(rx||ry){
                canvas.charge(16*pixels);
                std::vector<uint16_t> plane(pixels);
                std::vector<unsigned> queue(std::max(w,h));
                std::vector<uint16_t> line(queue.size());
                auto axis=[&](unsigned count,unsigned rows,unsigned stride,unsigned step,unsigned r){
                    if(!r)return;
                    for(unsigned j=0;j<rows;++j){
                        auto p=plane.data()+j*step;
                        unsigned first=0,last=0,k=0;
                        for(unsigned i=0;i<count;++i){
                            if(first<last&&queue[first]+r<i)++first;
                            for(;k<count&&k<=i+r;++k){
                                while(last>first && (high?p[queue[last-1]*stride]<=p[k*stride]:
                                                        p[queue[last-1]*stride]>=p[k*stride]))--last;
                                queue[last++]=k;
                            }
                            line[i]=(!high&&(i<r||i+r>=count))?0:p[queue[first]*stride];
                        }
                        for(unsigned i=0;i<count;++i)p[i*stride]=line[i];
                    }
                };
                Surface dst(size);
                for(unsigned c:{3u,0u,1u,2u}){
                    for(size_t j=0;j<pixels;++j)
                        plane[j]=uint16_t(result[4*j+c]*(c==3?1:result[4*j+3]));
                    axis(w,h,1,w,rx);
                    axis(h,w,w,1,ry);
                    for(size_t j=0;j<pixels;++j){
                        unsigned alpha=dst[4*j+3];
                        dst[4*j+c]=Byte(c==3?plane[j]:alpha?(plane[j]+alpha/2)/alpha:0);
                    }
                }
                result.swap(dst);
            }
        }else if(tag=="feComposite" || tag=="feBlend"){
            auto op=a.get("operator","over");
            auto mode=a.get("mode","normal");
            const bool polar=mode=="color"||mode=="luminosity"||mode=="hue"||mode=="saturation";
            need(polar||mode=="normal"||mode=="multiply"||mode=="screen"||mode=="darken"||mode=="lighten"||
                 mode=="overlay"||mode=="hard-light"||mode=="soft-light"||mode=="difference"||
                 mode=="exclusion"||mode=="color-dodge"||mode=="color-burn");
            auto &second=input(a.get("in2","SourceGraphic"));
            if(polar){
                // Non-separable CSS blend modes. Work on straight BGR, then
                // use the same source-over compositor as the separable modes.
                using Triplet=std::array<double,3>;
                auto lum=[](Triplet v){return .11*v[0]+.59*v[1]+.30*v[2];};
                auto sat=[](Triplet v){return std::max({v[0],v[1],v[2]})-std::min({v[0],v[1],v[2]});};
                for(size_t j=0;j<size;j+=4){
                    if(!result[j+3]||!second[j+3])continue;
                    Triplet s{},b{};
                    for(unsigned k=0;k<3;++k){s[k]=result[j+k];b[k]=second[j+k];}
                    auto v=(mode=="color"||mode=="hue")?s:b;
                    if(mode=="hue"||mode=="saturation"){
                        auto level=sat(mode=="hue"?b:s);
                        auto low=std::min({v[0],v[1],v[2]}),range=sat(v);
                        for(auto& c:v)c=range?(c-low)*level/range:0.;
                    }
                    auto light=lum(mode=="luminosity"?s:b),shift=light-lum(v);
                    for(auto& c:v)c+=shift;
                    auto lo=std::min({v[0],v[1],v[2]}),hi=std::max({v[0],v[1],v[2]});
                    for(unsigned k=0;k<3;++k){
                        auto c=v[k];
                        if(lo<0)c=light+(c-light)*light/(light-lo);
                        if(hi>255)c=light+(c-light)*(255-light)/(hi-light);
                        result[j+k]=Byte(std::clamp(std::lerp(s[k],c,second[j+3]/255.),0.,255.)+.5);
                    }
                }
            }else if(mode!="normal"){
                for(size_t j=0;j<size;j+=4){
                    unsigned alpha=second[j+3];
                    for(unsigned k=0;k<3;++k){
                        unsigned a=result[j+k],b=second[j+k];
                        unsigned c;
                        if(mode=="multiply")c=(a*b+127)/255;
                        else if(mode=="screen")c=255-((255-a)*(255-b)+127)/255;
                        else if(mode=="darken")c=std::min(a,b);
                        else if(mode=="lighten")c=std::max(a,b);
                        else if(mode=="difference")c=std::max(a,b)-std::min(a,b);
                        else if(mode=="exclusion")c=a+b-(2*a*b+127)/255;
                        else if(mode=="color-dodge")c=!b?0:a==255?255:std::min(255u,(255*b+(255-a)/2)/(255-a));
                        else if(mode=="color-burn")c=b==255?255:!a?0:255-std::min(255u,(255*(255-b)+a/2)/a);
                        else if(mode=="soft-light"){
                            double x=a/255.,y=b/255.;
                            double d=y<=.25?((16*y-12)*y+4)*y:std::sqrt(y);
                            c=unsigned(255*std::clamp(y+(2*x-1)*(x<=.5?y*(1-y):d-y),0.,1.)+.5);
                        }else c=(mode=="overlay"?b:a)<128?(2*a*b+127)/255:
                            255-(2*(255-a)*(255-b)+127)/255;
                        result[j+k]=Byte(((255-alpha)*a+alpha*c+127)/255);
                    }
                }
            }
            if(op=="over"){
                Surface back=second;
                composite(back,result);
                result.swap(back);
            }else if(op=="atop"||op=="xor"||op=="arithmetic"){
                double k1=a.value("k1"),k2=a.value("k2"),k3=a.value("k3"),k4=a.value("k4");
                for(size_t j=0;j<size;j+=4){
                    double left=result[j+3]/255.,right=second[j+3]/255.;
                    auto combine=[&](double u,double v){
                        return op=="arithmetic"?k1*u*v+k2*u+k3*v+k4:
                            u*(op=="atop"?right:1-right)+v*(1-left);
                    };
                    double alpha=std::clamp(combine(left,right),0.,1.);
                    for(unsigned c=0;c<3;++c){
                        double value=combine(result[j+c]*left/255.,second[j+c]*right/255.);
                        result[j+c]=alpha?Byte(255*std::clamp(value/alpha,0.,1.)+.5):0;
                    }
                    result[j+3]=Byte(255*alpha+.5);
                }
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
    S mask,filter,maskMode;
    Surface background,subject;
    Matrix matrix;
    double opacity{};
    bool alpha{},inverse{},linear{};
    unsigned maskOpacity=255;
    std::optional<Painted> parent;
    Attributes maskRegion;
    Region bounds{};
    std::shared_ptr<const Clip> clip;
};
void clip(Canvas &canvas, Style &style, S ref, const Definitions &defs, unsigned &vertices, bool document) {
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
    std::shared_ptr<Clip> mask;
    std::vector<Matrix> groups;
    for (;;) {
        trim(input);
        if (take(input, "</clipPath")){
            need(groups.empty());
            break;
        }
        if (take(input, "</g")){
            trim(input);
            need(take(input,">")&&!groups.empty());
            matrix=groups.back();groups.pop_back();
            continue;
        }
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
        if(tag=="defs"&&leaf)continue;
        if(tag=="g"){
            need(groups.size()<32&&shape.get("clip-path").empty()&&shape.get("mask").empty());
            if(!leaf){groups.push_back(matrix);matrix=local;}
            continue;
        }
        // Resolve local use chains through the existing bounded definition
        // table. Preserve the original tag for the matching XML close.
        S geometry=tag;
        for(unsigned depth=0;geometry=="use";++depth){
            need(depth<16);
            auto xml=defs.find(shape.get("href",shape.get("xlink:href")));
            canvas.charge(xml.size());
            local.append({1,0,0,1,shape.value("x"),shape.value("y")});
            auto rule=shape.get("clip-rule","nonzero");
            need(take(xml,"<"));
            geometry=name(xml);
            bool simple=false;
            shape=attributes(xml,simple);
            shape.style();
            if(shape.get("clip-rule").empty())shape.add("clip-rule",rule);
            local.transform(shape.get("transform"));
        }
        Geometry g{local, {}, vertices};
        g.shape(geometry, shape);
        if (!mask) {
            // Skip redundant full-page clips in imported artwork. Retain
            // any inherited clip and validate the closing tag first.
            if (leaf && clean(input).starts_with("</clipPath") && g.paths.size() == 1) {
                const auto &p = g.paths[0];
                if (p.size() == 4 || (p.size() == 5 && p.front().x == p.back().x && p.front().y == p.back().y)) {
                    auto a = p[0], b = p[1], c = p[2], d = p[3];
                    if (((a.y == b.y && b.x == c.x && c.y == d.y && d.x == a.x) ||
                         (a.x == b.x && b.y == c.y && c.x == d.x && d.y == a.y))) {
                        auto sample = [](double x, unsigned limit) {
                            return int(std::ceil(4 * std::clamp(x,0.,double(limit)) - .5));
                        };
                        auto w = canvas.im.width, h = canvas.im.height;
                        int x0 = sample(std::min(a.x,c.x),w), x1 = sample(std::max(a.x,c.x),w);
                        int y0 = sample(std::min(a.y,c.y),h), y1 = sample(std::max(a.y,c.y),h);
                        if (!x0 && !y0 && x1 == int(w*4) && y1 == int(h*4)) return;
                        // A PDF form can nest its BBox inside the page's
                        // current rectangular clip. Intersect in sample
                        // space, keeping fractional edges and avoiding a
                        // page-sized mask for each nested rectangle.
                        if (document && style.clip && style.clip->width==w) {
                            x0=std::max(x0,style.clip->left);
                            x1=std::min(x1,style.clip->right);
                            y0=std::max(y0,style.clip->top);
                            y1=std::min(y1,style.clip->bottom);
                        }
                        if (!style.clip || (document && style.clip->width==w)) {
                            style.clip = std::make_shared<Clip>(Clip{{}, w, x0,y0,x1,y1});
                            return;
                        }
                    }
                }
            }
            canvas.charge(pixels * 3);
            mask = std::make_shared<Clip>();
            mask->mask.resize(pixels);
        }
        canvas.paint(g.paths, {0, 0, 0, 255}, 1, shape.get("clip-rule") == "evenodd", {}, local, nullptr, &mask->mask);
        if (!leaf) {
            trim(input);
            need(take(input, "</") && name(input) == tag);
            trim(input);
            need(take(input, ">"));
        }
    }
    if (!mask) {
        canvas.charge(pixels * 3);
        mask = std::make_shared<Clip>();
        mask->mask.resize(pixels);
    }
    if (style.clip)
        for (size_t i = 0; i < pixels; ++i)
            mask->mask[i] = Byte((mask->mask[i] * (*style.clip)[i] + 127) / 255);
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
Image embedded_raster(S ref){
    bool png=take(ref,"data:image/png;base64,");
    bool webp=take(ref,"data:image/webp;base64,");
    need(png||webp||take(ref,"data:image/jpeg;base64,"));
    auto data=base64(ref);
    png=has_png_signature(data);
    webp=has_webp_signature(data);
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
    Image src;
    if(webp){
        auto container=parse_webp(data);
        need(!container.animated&&container.frames.size()==1&&std::uint64_t(container.width)*container.height<=16*1024*1024);
        src=decode_webp_frame(data,container.frames.front());
    }else src=png?decode_png(data):decode_jpeg(data);
    return src;
}
void embedded(Canvas& canvas,const Attributes& a,const Style& style,SvgAssets* assets){
    if(style.opacity==0)return;
    auto ref=a.get("href",a.get("xlink:href"));
    Image local;
    const Image* layer=nullptr;
    if(assets&&assets->rasterLibrary&&take(ref,"#local")){
        unsigned id=0;
        const auto end=ref.data()+ref.size();
        auto result=::cpv::read_number(ref.data(),end,id);
        need(result.ec==std::errc{}&&result.ptr==end&&assets->rasterLibrary->contains(id));
        layer=&assets->rasterLibrary->at(id);
    }else if(assets&&take(ref,"#raster")){
        unsigned id=0;auto result=::cpv::read_number(ref.data(),ref.data()+ref.size(),id);
        need(result.ec==std::errc{}&&result.ptr==ref.data()+ref.size()&&(assets->decoded.contains(id)||assets->encoded.contains(id)));
        if(!assets->decoded.contains(id)){
            local=embedded_raster(assets->encoded.at(id));
            if(local.pixels.size()+assets->bytes<=64u*1024*1024){
                assets->bytes+=local.pixels.size();assets->decoded.emplace(id,std::move(local));
            }
        }
        if(assets->decoded.contains(id))layer=&assets->decoded.at(id);
    }else local=embedded_raster(ref);
    auto& src=layer?*layer:local;
    auto& out=canvas.im;
    const bool stencil = assets && assets->document && a.get("data-stencil") == "1";
    canvas.charge(std::uint64_t(src.width)*src.height);
    auto m=style.matrix;
    double x=a.value("x"),y=a.value("y"),w=a.value("width",src.width),h=a.value("height",src.height);
    need(w>0&&h>0);
    double sx=w/src.width,sy=h/src.height;
    if(a.get("preserveAspectRatio")!="none")sx=sy=std::min(sx,sy);
    m.append({sx,0,0,sy,x+(w-sx*src.width)/2,y+(h-sy*src.height)/2});
    double det=m.a*m.d-m.b*m.c;
    if(std::abs(det)<=1e-14)return;
    // A raster wrapped at its native size needs no interpolation.
    if (!stencil && !style.clip && style.opacity == 1 && m.a == 1 && m.d == 1 && m.b == 0 && m.c == 0 &&
        m.e == 0 && m.f == 0 && src.width == out.width && src.height == out.height) {
        bool opaque = true;
        for (size_t i = 3; i < src.pixels.size(); i += 4)
            if (src.pixels[i] != 255) {
                opaque = false;
                break;
            }
        if (opaque) {
            if(layer)out.pixels=src.pixels;else out.pixels.swap(local.pixels);
            return;
        }
    }
    double left=out.width,right=0,top=out.height,bottom=0;
    for(double x:{0.,double(src.width)})for(double y:{0.,double(src.height)}){
        auto v=m({x,y});
        left=std::min(left,v.x);right=std::max(right,v.x);
        top=std::min(top,v.y);bottom=std::max(bottom,v.y);
    }
    // Charge only the device pixels actually visited. Small repeated
    // stencils should not cost an entire page on every placement.
    if (right <= 0 || bottom <= 0 || left >= out.width || top >= out.height) return;
    auto xBegin=unsigned(std::max(0.,left)), yBegin=unsigned(std::max(0.,top));
    auto xEnd=unsigned(std::ceil(std::min(double(out.width),right)));
    auto yEnd=unsigned(std::ceil(std::min(double(out.height),bottom)));
    canvas.charge(std::uint64_t(xEnd-xBegin)*(yEnd-yBegin));
    canvas.painted.include(xBegin,yBegin,xEnd,yEnd);
    for(unsigned row=yBegin;row<yEnd;++row)
    for(unsigned col=xBegin;col<xEnd;++col){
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
            for(unsigned k=0;k<3;++k)channels[k]+=weight*(stencil ? style.fill[k] : p[k]);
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
// Consume one XML character. Never resolve a DTD, a custom entity or a URI.
unsigned nextGlyph(S& str){
    unsigned ch=static_cast<unsigned char>(str.front());str.remove_prefix(1);
    if(ch>=192){
        unsigned n=ch<224?1:ch<240?2:3;ch&=(1u<<(6-n))-1;
        while(n--){need(!str.empty()&&(str.front()&192)==128);ch=ch*64+(str.front()&63);str.remove_prefix(1);}
    }else if(ch=='&'){
        if(take(str,"lt;"))return '<';
        if(take(str,"gt;"))return '>';
        if(take(str,"amp;"))return '&';
        if(take(str,"quot;"))return '"';
        if(take(str,"apos;"))return 39;
        if(take(str,"#")){
            const unsigned radix=take(str,"x")?16:10;
            unsigned v=0,n=0;
            while(!str.empty()&&str.front()!=';'){
                auto c=str.front();
                unsigned digit=(c>='0'&&c<='9')?c-'0':(c>='a'&&c<='f')?c-'a'+10:
                               (c>='A'&&c<='F')?c-'A'+10:16;
                need(digit<radix&&++n<=8);
                v=v*radix+digit;need(v<=0x10ffff);
                str.remove_prefix(1);
            }
            need(n&&take(str,";")&&(v<0xd800||v>0xdfff));
            return v;
        }
    }
    return ch;
}
struct TextMetrics{
    unsigned count=0,spaces=0;
    explicit TextMetrics(S text){
        while(!text.empty()){++count;spaces+=nextGlyph(text)==' ';}
    }
};
double lettering(Geometry& g,S str,const Attributes& a,const Style& style,double pen,double baseline){
    constexpr S keys="ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789()-+.:/<>&,!?";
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
        {0,0,0,31,0,0,0},{0,4,4,31,4,4,0},{0,0,0,0,0,0,4},{0,0,4,0,0,4,0},{1,1,2,4,8,16,16},
        {2,4,8,16,8,4,2},{8,4,2,1,2,4,8},{12,18,20,8,21,18,13},{0,0,0,0,0,4,8},{4,4,4,4,4,0,4},{14,17,1,2,4,0,4}
    };
    static_assert(std::size(glyphs)==keys.size());
    // Compact, deterministic Cyrillic companion to the original Latin face.
    constexpr unsigned cyr[][7]={
        {14,17,17,31,17,17,17},{31,16,16,30,17,17,30},{30,17,17,30,17,17,30},{31,16,16,16,16,16,16},
        {6,10,10,10,10,31,17},{31,16,16,30,16,16,31},{21,21,14,4,14,21,21},{14,17,1,6,1,17,14},
        {17,17,19,21,25,17,17},{10,4,17,19,21,25,17},{17,18,20,24,20,18,17},{7,9,9,9,9,9,17},
        {17,27,21,21,17,17,17},{17,17,17,31,17,17,17},{14,17,17,17,17,17,14},{31,17,17,17,17,17,17},
        {30,17,17,30,16,16,16},{15,16,16,16,16,16,15},{31,4,4,4,4,4,4},{17,17,17,15,1,17,14},
        {4,14,21,21,21,14,4},{17,17,10,4,10,17,17},{18,18,18,18,18,31,1},{17,17,17,15,1,1,1},
        {21,21,21,21,21,21,31},{21,21,21,21,21,31,1},{24,8,8,14,9,9,14},{17,17,17,25,21,21,25},
        {16,16,16,30,17,17,30},{14,17,1,7,1,17,14},{18,21,21,29,21,21,18},{15,17,17,15,5,9,17},
        {10,0,31,16,30,16,31}
    };
    // Each of the 32 possible glyph rows has at most three ink runs.
    static constexpr auto runs=[]{
        struct Row { unsigned n{},start[3]{},width[3]{}; };
        std::array<Row,32> result{};
        for(unsigned bits=1;bits<32;++bits){
            auto& r=result[bits];
            for(unsigned i=0;i<5;){
                if(!(bits&(16>>i))){++i;continue;}
                unsigned begin=i++;
                while(i<5&&(bits&(16>>i)))++i;
                r.start[r.n]=begin;
                r.width[r.n++]=i-begin;
            }
        }
        return result;
    }();
    double size=style.fontSize,x=pen+a.value("dx"),y=baseline+a.value("dy");
    need(size>=0&&size<=4096&&str.size()<=8192);
    auto anchor=style.anchor;
    double dx=size/10*style.stretch,dy=size/9;
    bool heavy=style.fontWeight=="bold"||style.fontWeight=="700"||style.fontWeight=="800"||style.fontWeight=="900";
    bool italic=style.fontStyle=="italic"||style.fontStyle=="oblique";
    const TextMetrics metrics(str);
    double advance=dx*(style.fontFamily=="monospace"?6.25:6)+style.tracking;
    double span=metrics.count*advance+metrics.spaces*style.wordGap;
    if(!a.get("textLength").empty()&&span>0&&metrics.count){
        const auto requested=a.value("textLength");
        need(requested>=0&&requested<=1000000);
        if(a.get("lengthAdjust")=="spacingAndGlyphs"){
            dx*=requested/span;advance=(requested-metrics.spaces*style.wordGap)/metrics.count;
        }else if(metrics.count>1)advance+=(requested-span)/(metrics.count-1);
        span=requested;
    }
    x-=(anchor=="middle"?.5:anchor=="end"?1.:0.)*span;
    const double lineStart=x;
    y-=style.baselineShift;
    if(style.baselineMode=="middle"||style.baselineMode=="central")y+=3.5*dy;
    else if(style.baselineMode=="hanging"||style.baselineMode=="text-before-edge")y+=7*dy;
    while(!str.empty()){
        auto ch=nextGlyph(str);
        bool lower=(ch>='a'&&ch<='z')||(ch>=1072&&ch<=1103)||ch==1105;
        auto k=ch<128?keys.find(char(lower?ch-32:ch)):S::npos;
        const unsigned* bits=k==S::npos?nullptr:glyphs[k];
        if(ch>=1040&&ch<=1103)bits=cyr[(ch-1040)%32];
        if(ch==1025||ch==1105)bits=cyr[32];
        if(style.textCase=="uppercase")lower=false;
        if(style.textCase=="lowercase"&&((ch>='A'&&ch<='Z')||(ch>=1040&&ch<=1071)||ch==1025))lower=true;
        if(bits)for(unsigned row=0;row<7;++row){
            double h=lower?dy*(style.smallCaps?.86:.8):dy;
            const auto &ink=runs[bits[row]];
            for(unsigned i=0;i<ink.n;++i){
                double u=x+ink.start[i]*dx+(italic?(7-row)*h*.18:0),v=y-(7-row)*h;
                double w=(ink.width[i]+(heavy?.25:0.))*dx;
                g.move({u,v});g.line({u+w,v});g.line({u+w,v+h});g.line({u,v+h});g.close();
            }
        }
        x+=advance+(ch==' '?style.wordGap:0.);
    }
    if(!style.decoration.empty() && x>lineStart){
        auto rule=[&](double v){
            double thick=std::max(.01,size/16);
            g.move({lineStart,v});g.line({x,v});g.line({x,v+thick});g.line({lineStart,v+thick});g.close();
        };
        if(style.decoration.find("underline")!=S::npos)rule(y+dy*.5);
        if(style.decoration.find("line-through")!=S::npos)rule(y-dy*3.5);
        if(style.decoration.find("overline")!=S::npos)rule(y-dy*8);
    }
    return x;
}
void text_on_path(Canvas &canvas,const Definitions& defs,S text,const Attributes& span,Style run,unsigned& vertices){
    auto xml=defs.find(span.get("href",span.get("xlink:href")));
    canvas.charge(xml.size());
    need(take(xml,"<path"));bool leaf=false;
    auto attr=attributes(xml,leaf);
    Geometry route{{},{},vertices};route.matrix.transform(attr.get("transform"));
    route.path(attr.get("d"));
    if(route.paths.empty())return;
    const auto &line=route.paths.front();
    double total=0;
    for(size_t j=1;j<line.size();++j)total+=(line[j]-line[j-1]).norm();
    auto start=span.get("startOffset","0");
    double offset=start.ends_with("%")?total*Gradient::fraction(start):length(start);
    std::string plain;
    if(text.find('<')!=S::npos){
        need(text.size()<=16384);
        S part=text;
        unsigned level=0;
        while(!part.empty()){
            if(take(part,"<tspan")){
                bool simple=false;auto attrs=attributes(part,simple);
                if(!simple)need(++level<=16);
            }else if(take(part,"</tspan>")){need(level>0);--level;}
            else if(take(part,"<!--"))until(part,"-->");
            else{need(part.front()!='<');plain+=part.front();part.remove_prefix(1);}
        }
        need(!level);text=plain;
    }
    auto advance=run.fontSize*run.stretch*(run.fontFamily=="monospace"?.625:.6)+run.tracking;
    const TextMetrics metrics(text);
    offset-=(run.anchor=="middle"?.5:run.anchor=="end"?1.:0.)*(metrics.count*advance+metrics.spaces*run.wordGap);
    run.anchor={};
    size_t k=1;
    double position=0;
    Geometry glyphs{run.matrix,{},vertices};
    need(text.size()<=4096);
    while(!text.empty()){
        auto before=text;
        auto ch=nextGlyph(text);
        auto glyph=before.substr(0,before.size()-text.size());
        auto center=offset+.5*advance;offset+=advance+(ch==' '?run.wordGap:0.);
        if(center<0)continue;
        while(k<line.size()){
            auto delta=line[k]-line[k-1];auto len=delta.norm();
            if(len>0&&center<=position+len){
                double dx=delta.x/len,dy=delta.y/len;
                auto q=line[k-1]+delta*((center-position)/len);
                glyphs.matrix=run.matrix;
                glyphs.matrix.append({dx,dy,-dy,dx,q.x,q.y});
                lettering(glyphs,glyph,{},run,-advance*.5,0);
                break;
            }
            position+=len;++k;
        }
        if(k==line.size())break;
    }
    canvas.draw(glyphs,run);
}
double clock_ms(S s,bool offset=false){
    auto v=number(s);
    if(take(s,":")){
        need(v>=0 && v==std::floor(v));
        auto seconds=number(s);
        if(take(s,":")){
            need(seconds>=0 && seconds<60 && seconds==std::floor(seconds));
            v=v*60+seconds;
            seconds=number(s);
        }
        need(seconds>=0 && seconds<60 && s.empty());
        v=v*60+seconds;
    }
    need(s.empty() || s=="ms" || s=="s" || s=="min" || s=="h");
    v*=s=="ms"?1:s=="min"?60000:s=="h"?3600000:1000;
    need(offset || v>0);
    return offset?v:std::max(1.,v);
}
// Simple author rules, ordered by ID, class, tag and source order.
// External stylesheets, scripting and complex selectors are not evaluated.
void cascade(Attributes &a,S tag,S css,S parent={},const Style* inherited=nullptr) {
    struct Rule {
        unsigned specificity;
        S declarations;
    };
    std::vector<Rule> matches;
    auto classes = a.get("class");
    need(classes.size() <= 2048);
    auto hasClass = [](S names,S key) {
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
            if(sel==":root" && !inherited && tag=="svg"){
                best=std::max(65u,best);
                continue;
            }
            unsigned ancestor=0;
            // Attribute selectors match only attributes of the current
            // element. No URL lookup, namespace expansion or code execution.
            bool selected=true;
            while(sel.ends_with("]")){
                const auto at=sel.rfind('[');
                if(at==S::npos){selected=false;break;}
                need(++checked<=512);
                auto expr=clean(sel.substr(at+1,sel.size()-at-2));
                auto eq=expr.find('=');
                auto key=clean(expr.substr(0,eq));
                char op=0;
                if(eq!=S::npos&&!key.empty()&&S("~^$*|").find(key.back())!=S::npos){
                    op=key.back();key=clean(key.substr(0,key.size()-1));
                }
                auto value=a.get(key);
                if(key.empty()||!value.data()){selected=false;break;}
                if(eq!=S::npos){
                    auto token=clean(expr.substr(eq+1));
                    if(token.size()>=2&&(token.front()=='"'||token.front()==39)&&token.back()==token.front())
                        token=token.substr(1,token.size()-2);
                    if(!op)selected=value==token;
                    else if(token.empty())selected=false;
                    else if(op=='~')selected=hasClass(value,token);
                    else if(op=='^')selected=value.starts_with(token);
                    else if(op=='$')selected=value.ends_with(token);
                    else if(op=='*')selected=value.find(token)!=S::npos;
                    else selected=value==token||(value.starts_with(token)&&value[token.size()]=='-');
                    if(!selected)break;
                }
                ancestor+=64;
                sel=sel.substr(0,at);
                if(sel.empty())sel="*";
            }
            if(!selected)continue;
            auto cut=sel.find_last_of(" >");
            if(cut!=S::npos&&inherited){
                auto prefix=clean(sel.substr(0,cut));
                if(prefix.ends_with(">"))prefix=clean(prefix.substr(0,prefix.size()-1));
                sel=clean(sel.substr(cut+1));
                auto name=prefix.substr(0,prefix.find_first_of(".#"));
                if(!name.empty() && name!="*" && name!=parent)continue;
                prefix.remove_prefix(name.size());
                ancestor+=name.empty()||name=="*"?0:1;
                bool match=true;
                while(!prefix.empty()){
                    bool id=prefix.front()=='#';
                    prefix.remove_prefix(1);
                    auto key=prefix.substr(0,prefix.find_first_of(".#"));
                    need(++checked<=512);
                    if(key.empty() || !(id?key==inherited->nodeId:hasClass(inherited->classes,key))){match=false;break;}
                    ancestor+=id?65536:64;
                    prefix.remove_prefix(key.size());
                }
                if(!match)continue;
            }
            if (sel.empty() || sel.find_first_of(" >+~:[\t\r\n") != S::npos)
                continue;
            auto element = sel.substr(0, sel.find_first_of(".#"));
            if (!element.empty() && element != "*" && element != tag)
                continue;
            sel.remove_prefix(element.size());
            unsigned score=ancestor+(element.empty()||element=="*"?1:2);
            while (!sel.empty()) {
                bool id = sel.front() == '#';
                sel.remove_prefix(1);
                auto token = sel.substr(0, sel.find_first_of(".#"));
                need(++checked <= 512);
                if (token.empty() || !(id ? a.get("id") == token : hasClass(classes,token))) {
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
            if (key != "style")
                a.add(key, val);
    }
}
Point transform_origin(S s,Point offset,Point extent){
    if(s.empty())return {};
    auto first=s.substr(0,s.find_first_of(space));
    auto second=clean(s.substr(first.size()));
    if(first=="top"||first=="bottom"||second=="left"||second=="right")
        std::swap(first,second);
    auto coordinate=[](S value,double start,double span,bool horizontal){
        if(value.empty()||value=="center")return start+span*.5;
        if(value==(horizontal?"left":"top"))return start;
        if(value==(horizontal?"right":"bottom"))return start+span;
        return start+(value.ends_with("%")?Gradient::fraction(value)*span:length(value));
    };
    return {coordinate(first,offset.x,extent.x,true),coordinate(second,offset.y,extent.y,false)};
}
struct Timeline {
    double ms{};
    S css;
    bool active{};
    std::string animatedFill,animatedStroke,animatedGeometry;
    double unchangedUntil=1.e18;
    Point viewOffset{},viewExtent{};
    unsigned links{};
    // Resolve local SMIL syncbases without simulating every earlier frame.
    // A clock followed by a link back to its chain gives one repeat period.
    // Unanchored cycles, missing targets and unknown events cannot fire.
    std::optional<double> startTime(S spec,const Definitions& defs){
        struct Event{double time,anchor;S restart;};
        auto resolve=[&](S value)->std::optional<Event>{
            double delta=0;
            for(unsigned depth=0;depth<64;++depth){
                auto sep=value.find(';');
                S first=clean(value.substr(0,sep));
                if(first=="indefinite")return {};
                auto dot=first.rfind(".begin");
                bool end=dot==S::npos;
                if(end)dot=first.rfind(".end");
                if(dot==S::npos){
                    if(first.empty()||S("+-.0123456789").find(first[0])==S::npos)return {};
                    double anchor=clock_ms(first,true);
                    return Event{delta+anchor,anchor,sep==S::npos?S{}:clean(value.substr(sep+1))};
                }
                need(++links<=65536&&dot<=256);
                auto it=defs.cues.find(first.substr(0,dot));
                if(it==defs.cues.end())return {};
                auto cue=it->second;
                auto offset=clean(first.substr(dot+(end?4:6)));
                if(!offset.empty())delta+=clock_ms(offset,true);
                if(end){
                    if(cue.repeat=="indefinite"||cue.dur.empty()||cue.dur=="indefinite")return {};
                    delta+=clock_ms(cue.dur)*length(cue.repeat);
                }
                value=cue.begin;
            }
            return {};
        };
        auto event=resolve(spec);
        if(!event)return {};
        double start=event->time;
        if(!event->restart.empty()){
            auto next=resolve(event->restart);
            if(next){
                // Offsets on dependent events shift their first start but
                // do not change the interval between successive events.
                double period=next->time-event->anchor;
                if(next->restart.empty()&&period>0){
                    if(ms>=start+period)start+=period;
                    else{unchangedUntil=std::min(unchangedUntil,start+period);active=true;}
                }else if(period>=1){
                    if(ms>=start)start+=std::floor((ms-start)/period)*period;
                    unchangedUntil=std::min(unchangedUntil,start+period);
                    active=true;
                }
            }
        }
        return start;
    }
    void apply(Attributes& a,S tag,S& children,bool leaf,Matrix& transform,unsigned& vertices,
               const Definitions& defs,const char* parent){
        if(!css.empty()){
            // Only local, declarative keyframes. Ignore unsupported
            // properties rather than walking into the next @keyframes.
            auto action=a.get("animation");
            auto id=a.get("animation-name"),length=a.get("animation-duration");
            auto iterations=a.get("animation-iteration-count");
            auto direction=a.get("animation-direction");
            auto delay=a.get("animation-delay");
            auto timing=a.get("animation-timing-function");
            auto fill=a.get("animation-fill-mode");
            while(!action.empty()){
                auto token=action.substr(0,action.find_first_of(space));
                if((token.starts_with("cubic-bezier(")||token.starts_with("steps("))&&action.find(')')!=S::npos)
                    token=action.substr(0,action.find(')')+1);
                action=clean(action.substr(token.size()));
                if(token.empty())continue;
                if(token=="reverse"||token=="alternate"||token=="alternate-reverse"||token=="normal")direction=token;
                else if(token=="infinite")iterations=token;
                else if(token=="linear"||token.starts_with("ease")||token.starts_with("steps(")||
                        token.starts_with("cubic-bezier(")||token=="step-start"||token=="step-end")timing=token;
                else if(token=="both"||token=="forwards"||token=="backwards"||token=="none")fill=token;
                else if(S("0123456789.+-").find(token.front())!=S::npos){
                    if(token.ends_with("s"))(length.empty()?length:delay)=token;
                    else iterations=token;
                }else if(token!="linear"&&!token.starts_with("ease")&&token!="both"&&token!="forwards"&&
                         token!="backwards"&&token!="running"&&token!="paused"&&token!="none")id=token;
            }
            if(!id.empty()&&!length.empty()){
                auto key=css.find("@keyframes "+std::string(id));
                if(key!=S::npos){
                    auto block=clean(css.substr(key+11+id.size()));
                    if(take(block,"{")){
                        unchangedUntil=0;
                        const double duration=clock_ms(length);
                        double elapsed=(ms-(delay.empty()?0:clock_ms(delay,true)))/duration;
                        double repeat=iterations=="infinite"?1e18:iterations.empty()?1:number(iterations);
                        need(repeat>=0);
                        active|=elapsed<repeat;
                        if((elapsed<0&&fill!="both"&&fill!="backwards")||
                           (elapsed>=repeat&&fill!="both"&&fill!="forwards"))block="}";
                        const double progress=std::clamp(elapsed,0.,repeat);
                        double turn=std::floor(progress);
                        if(progress>0&&progress==repeat&&turn==progress)--turn;
                        double t=progress-turn;
                        if((direction=="reverse"||direction=="alternate-reverse")!=
                           (direction.starts_with("alternate")&&std::fmod(turn,2.)==1))t=1-t;
                        Attributes first,last;
                        double lo=-1,hi=2;
                        for(unsigned n=0;;++n){
                            trim(block);
                            if(take(block,"}"))break;
                            need(n<128);
                            auto step=clean(until(block,"{")),values=clean(until(block,"}"));
                            Attributes fields;
                            fields.add("style",values);fields.style();
                            for(unsigned k=0;!step.empty();++k){
                                need(k<128);
                                auto comma=step.find(',');
                                auto at=clean(step.substr(0,comma));
                                step=comma==S::npos?S{}:clean(step.substr(comma+1));
                                double point;
                                if(at=="from")point=0;
                                else if(at=="to")point=1;
                                else if(at.ends_with("%"))point=number(at)/100;
                                else continue;
                                if(point>=0&&point<=1){
                                    if(point<=t&&point>=lo){first=fields;lo=point;}
                                    if(point>=t&&point<=hi){last=fields;hi=point;}
                                }
                            }
                        }
                        if(lo<0){first=last;lo=hi;}
                        if(hi>1){last=first;hi=lo;}
                        double f=hi>lo?(t-lo)/(hi-lo):0;
                        timing=first.get("animation-timing-function",timing);
                        if(timing.starts_with("steps(")||timing=="step-start"||timing=="step-end"){
                            double steps=1;
                            bool jump=timing=="step-start";
                            if(take(timing,"steps(")){
                                steps=number(timing);
                                need(steps>=1&&steps<=1000000&&steps==std::floor(steps));
                                jump=timing.starts_with("start")||timing.starts_with("jump-start");
                            }
                            f=std::min(1.,(std::floor(f*steps)+jump)/steps);
                        }else if(!timing.empty()&&timing!="linear"&&f>0&&f<1){
                            double x1=.25,y1=.1,x2=.25,y2=1;
                            if(timing=="ease-in"){x1=.42;y1=0;x2=1;}
                            else if(timing=="ease-out"){x1=0;y1=0;x2=.58;}
                            else if(timing=="ease-in-out"){x1=.42;y1=0;x2=.58;}
                            else if(take(timing,"cubic-bezier(")){
                                x1=number(timing);y1=number(timing);x2=number(timing);y2=number(timing);
                                need(x1>=0&&x1<=1&&x2>=0&&x2<=1&&timing==")");
                            }
                            auto curve=[](double u,double a,double b){return u*(3*(1-u)*((1-u)*a+u*b)+u*u);};
                            double l=0,r=1;
                            for(int j=0;j<22;++j){
                                double m=(l+r)*.5;
                                if(curve(m,x1,x2)<f)l=m;else r=m;
                            }
                            f=curve((l+r)*.5,y1,y2);
                        }
                        for(auto property:{"opacity","stroke-opacity","fill-opacity","stroke-width","stroke-dashoffset"})
                            if(!first.get(property).empty()&&!last.get(property).empty())
                                a.numeric.emplace_back(property,std::lerp(first.value(property),last.value(property),f));
                        auto from=first.get("transform"),to=last.get("transform");
                        if(take(from,"rotate(")&&take(to,"rotate(")){
                            auto angle=[](S s){
                                auto v=number(s);
                                need(s=="deg)"||s==")");
                                return v;
                            };
                            auto [x,y]=transform_origin(a.get("transform-origin"),viewOffset,viewExtent);
                            double r=std::lerp(angle(from),angle(to),f)*pi/180;
                            transform.append({1,0,0,1,x,y});
                            transform.append({std::cos(r),std::sin(r),-std::sin(r),std::cos(r)});
                            transform.append({1,0,0,1,-x,-y});
                        }
                    }
                }
            }
        }
        if(leaf)return;
        auto motion=defs.groupMotion.find(parent);
        const auto parentMatrix=transform;
        std::vector<std::pair<S,double>> starts;
        for(unsigned i=0;;++i){
            S range;
            if(motion!=defs.groupMotion.end()){
                if(i>=motion->second.size())return;
                range=motion->second[i];
            }
            S& input=range.empty()?children:range;
            trim(input);
            if(!input.starts_with("<animate") && !input.starts_with("<set "))return;
            need(i<16);
            input.remove_prefix(1);
            auto kind=name(input);
            bool empty=false;
            auto anim=attributes(input,empty);
            auto motionRef=empty?S{}:motionBody(input,kind);
            auto begin=anim.get("begin","0s");
            auto when=startTime(begin,defs);
            if(!when)continue;
            double start=*when;
            double period=kind=="set" && anim.get("dur","indefinite")=="indefinite" ? 1.e18:clock_ms(anim.get("dur"));
            if(ms<start){
                unchangedUntil=std::min(unchangedUntil,start);
                active=true;continue;
            }
            double phase=(ms-start)/period;
            auto repeatDur=anim.get("repeatDur");
            auto repeat=anim.get("repeatCount",repeatDur.empty()?"1":"indefinite");
            double repeats=repeat=="indefinite"?1.e18:length(repeat);
            if(!repeatDur.empty() && repeatDur!="indefinite")
                repeats=std::min(repeats,clock_ms(repeatDur)/period);
            auto end=anim.get("end");
            if(!end.empty() && end!="indefinite")
                repeats=std::min(repeats,(clock_ms(end,true)-start)/period);
            if(repeats<=0)continue;
            const bool running=phase<repeats;
            // Keep a conservative margin at all interval boundaries. Nested
            // animations constrain the same deadline, including delayed ones.
            double untilChange=0;
            if(running){
                if(std::abs(start)<1e10 && period<1e10 && ms<1e10)
                    untilChange=start+std::min(std::floor(phase)+1,repeats)*period-1;
                phase-=std::floor(phase);
                // A permanent set has no more deadlines after its begin.
                if(kind!="set" || period*repeats<1.e18)active=true;
            }else if(anim.get("fill")=="freeze"){
                phase=repeats-std::floor(repeats);
                if(!phase)phase=1;
            }else continue;
            auto hold=[&](bool equal){
                if(running)unchangedUntil=std::min(unchangedUntil,equal?untilChange:0.);
            };
            bool discrete=false;
            auto interval=[&](size_t n){
                need(n>=2);
                const double cycle=phase;
                double t=phase*(n-1);
                auto index=std::min(n-2,size_t(t));
                double f=t-index;
                auto times=anim.get("keyTimes");
                if(!times.empty()){
                    double previous=number(times);need(previous==0);
                    for(size_t j=1;j<n;++j){
                        need(take(times,";"));double next=number(times);
                        need(next>previous&&next<=1);
                        if(phase>=previous){index=j-1;f=std::min(1.,(phase-previous)/(next-previous));}
                        previous=next;
                    }
                    need(times.empty()&&(previous==1||anim.get("calcMode")=="discrete"));
                }
                // A key list can change inside a cycle even when the current
                // two endpoints are identical.
                auto mode=anim.get("calcMode");
                if(!anim.get("keyTimes").empty()){
                    if(n>2 || mode=="discrete")untilChange=0;
                }else if(mode=="discrete" || n>2){
                    auto slots=mode=="discrete"?n:n-1;
                    auto next=(std::floor(cycle*slots)+1)/slots;
                    untilChange=std::min(untilChange,ms+(next-cycle)*period-1);
                    discrete=mode=="discrete";
                }
                if(mode=="discrete"){
                    if(anim.get("keyTimes").empty()){
                        size_t slot=std::min(n-1,size_t(phase*n));
                        index=std::min(n-2,slot);
                        f=slot==n-1?1.:0.;
                    }else if(f<1)f=0;
                }else if(mode=="spline"){
                    S splines=anim.get("keySplines");
                    for(size_t j=0;j<index;++j)until(splines,";");
                    auto values=splines.substr(0,splines.find(';'));
                    double x1=number(values),y1=number(values),x2=number(values),y2=number(values);
                    need(values.empty()&&std::min({x1,y1,x2,y2})>=0&&std::max({x1,y1,x2,y2})<=1);
                    auto cubic=[](double t,double u,double v){
                        return t*(3*(1-t)*((1-t)*u+t*v)+t*t);
                    };
                    if(f>0&&f<1){
                        double lo=0,hi=1;
                        for(int j=0;j<22;++j){
                            double mid=(lo+hi)*.5;
                            if(cubic(mid,x1,x2)<f)lo=mid;else hi=mid;
                        }
                        f=cubic((lo+hi)*.5,y1,y2);
                    }
                }
                return std::pair{index,f};
            };
            auto endpoints=[&](S fallback){
                std::vector<S> keys;
                auto v=anim.get("values");
                if(v.empty())keys={anim.get("from",fallback),anim.get("to")};
                else while(!v.empty()){
                    need(keys.size()<1024);
                    auto n=v.find(';');keys.push_back(clean(v.substr(0,n)));
                    if(n==S::npos)break;
                    v.remove_prefix(n+1);
                }
                auto [k,f]=interval(keys.size());
                phase=f;return std::pair{keys[k],keys[k+1]};
            };
            if(kind=="animateTransform"){
                need(anim.get("attributeName")=="transform");
                if(anim.get("additive")!="sum")transform=parentMatrix;
                else transform.transform(a.get("transform"));
                if(!a.get("transform").empty())a.add("transform",{});
                auto type=anim.get("type");
                auto vector=[&](S v){
                    std::array<double,3> args{};
                    args[0]=number(v);
                    if(type=="rotate"){
                        if(!v.empty()){args[1]=number(v);args[2]=number(v);}
                    }else if(type!="skewX"&&type!="skewY"){
                        need(type=="translate"||type=="scale");
                        args[1]=v.empty()?(type=="scale"?args[0]:0):number(v);
                    }
                    need(v.empty());
                    return args;
                };
                auto [lhs,rhs]=endpoints(type=="scale"?"1":"0");
                auto from=vector(lhs),to=vector(rhs);
                hold(discrete || from==to);
                for(unsigned j=0;j<3;++j)from[j]+=(to[j]-from[j])*phase;
                auto [x,y,z]=from;
                if(type=="translate")transform.append({1,0,0,1,x,y});
                else if(type=="scale")transform.append({x,0,0,y});
                else if(type=="skewX")transform.append({1,0,std::tan(x*pi/180),1});
                else if(type=="skewY")transform.append({1,std::tan(x*pi/180),0,1});
                else{
                    auto r=x*pi/180;
                    transform.append({1,0,0,1,y,z});
                    transform.append({std::cos(r),std::sin(r),-std::sin(r),std::cos(r)});
                    transform.append({1,0,0,1,-y,-z});
                }
            }else if(kind=="animateMotion"){
                hold(false);
                Geometry route{{},{},vertices};
                auto path=anim.get("path");
                if(!motionRef.empty()){
                    S target=defs.find(motionRef);
                    need(take(target,"<")&&name(target)=="path");
                    bool leaf{};
                    auto shape=attributes(target,leaf);
                    route.matrix.transform(shape.get("transform"));
                    path=shape.get("d");
                }
                route.path(path);
                if(auto keys=anim.get("keyPoints");!keys.empty()){
                    std::vector<double> points;
                    for(;;){
                        const double v=number(keys);
                        need(v>=0&&v<=1&&points.size()<256);
                        points.push_back(v);
                        if(keys.empty())break;
                        need(take(keys,";"));
                    }
                    auto [segment,f]=interval(points.size());
                    phase=std::lerp(points[segment],points[segment+1],f);
                }
                need(route.paths.size()==1&&!route.paths.front().empty());
                const auto& line=route.paths.front();
                double total=0;
                for(size_t j=1;j<line.size();++j)total+=(line[j]-line[j-1]).norm();
                double distance=total*phase;
                Point pos=line.front(),direction{1,0};
                for(size_t j=1;j<line.size();++j){
                    auto delta=line[j]-line[j-1];
                    auto span=delta.norm();
                    if(span>0&&distance<=span){direction=delta;pos=line[j-1]+delta*(distance/span);break;}
                    pos=line[j];distance-=span;
                }
                transform.append({1,0,0,1,pos.x,pos.y});
                auto rotate=anim.get("rotate","0");
                if(rotate!="0"){
                    double r=rotate=="auto"||rotate=="auto-reverse"?
                        std::atan2(direction.y,direction.x)+(rotate=="auto-reverse"?pi:0):length(rotate)*pi/180;
                    transform.append({std::cos(r),std::sin(r),-std::sin(r),std::cos(r)});
                }
            }else{
                need(kind=="animate" || kind=="animateColor" || kind=="set");
                auto key=anim.get("attributeName");
                if(kind=="set"){
                    need(key=="fill"||key=="stroke"||key=="visibility"||key=="display"||key=="opacity"||
                         key=="x"||key=="y"||key=="width"||key=="height"||key=="cx"||key=="cy"||key=="r");
                    need(!anim.get("to").empty());
                    a.add(key,anim.get("to"));
                    hold(true);
                    continue;
                }
                if(key=="fill"||key=="stroke"){
                    auto [lhs,rhs]=endpoints(a.get(key,"black"));
                    auto l=color(lhs),r=color(rhs);
                    hold(discrete || l==r);
                    auto& out=key=="fill"?animatedFill:animatedStroke;
                    out="#";
                    for(auto ch:{2,1,0,3}){
                        auto v=unsigned(std::lerp(double(l[ch]),double(r[ch]),phase)+.5);
                        out+="0123456789abcdef"[v/16];out+="0123456789abcdef"[v%16];
                    }
                    continue;
                }
                if(key=="d"||key=="points"){
                    // Interpolate only matching command lists. Arc flags
                    // select a branch, so they must stay discrete.
                    auto [lhs,rhs]=endpoints(a.get(key));
                    hold(discrete||lhs==rhs);
                    if(phase==0||phase==1||lhs==rhs){a.add(key,phase==1?rhs:lhs);continue;}
                    need(animatedGeometry.empty()&&!lhs.empty());
                    auto command=[](S v){return !v.empty()&&S("MmZzLlHhVvCcSsQqTtAa").find(v.front())!=S::npos;};
                    char verb=0;
                    unsigned column=0;
                    trim(lhs);trim(rhs);
                    while(!lhs.empty()&&!rhs.empty()){
                        need(animatedGeometry.size()<512u*1024);
                        if(command(lhs)||command(rhs)){
                            need(lhs[0]==rhs[0]&&key=="d");
                            verb=lhs[0];column=0;
                            animatedGeometry+=verb;
                            lhs.remove_prefix(1);rhs.remove_prefix(1);
                            trim(lhs);trim(rhs);
                            continue;
                        }
                        double l=number(lhs),r=number(rhs);
                        bool flag=(verb=='a'||verb=='A')&&(column%7==3||column%7==4);
                        char text[48];
                        auto result=std::to_chars(text,text+48,flag?(phase<.5?l:r):std::lerp(l,r,phase));
                        need(result.ec==std::errc{});
                        animatedGeometry.append(text,result.ptr);
                        animatedGeometry+=' ';++column;
                    }
                    need(lhs.empty()&&rhs.empty());
                    a.add(key,animatedGeometry);
                    continue;
                }
                if(key=="stroke-dasharray"){
                    auto [lhs,rhs]=endpoints(a.get(key));
                    auto dash=[](S v){
                        double on=number(v),off=v.empty()?on:number(v);
                        need(v.empty()&&on>=0&&off>=0&&on+off>=.01);
                        return std::array{on,off};
                    };
                    auto l=dash(lhs),r=dash(rhs);
                    hold(discrete||l==r);
                    a.animatedDash=std::array{std::lerp(l[0],r[0],phase),std::lerp(l[1],r[1],phase)};
                    continue;
                }
                need(key=="stroke-opacity"||key=="stroke-width"||key=="rx"||key=="ry"||
                     key=="x1"||key=="x2"||key=="y1"||key=="y2"||key=="r"||key=="x"||key=="y"||key=="cx"||key=="cy"||key=="opacity"||
                     key=="stroke-dashoffset"||key=="width"||key=="height"||key=="fill-opacity");
                std::vector<double> values;
                auto list=anim.get("values");
                if(list.empty()){
                    double initial=anim.value("from",a.value(key,key.ends_with("opacity")||key=="stroke-width"?1:0));
                    double last=anim.get("to").empty() && !anim.get("by").empty()?
                        initial+anim.value("by"):anim.value("to");
                    values={initial,last};
                }
                else while(!list.empty()){
                    need(values.size()<1024);
                    values.push_back(number(list));
                    if(!list.empty())need(take(list,";"));
                }
                need(values.size()>=2);
                auto [index,f]=interval(values.size());
                if(anim.get("calcMode")=="paced"){
                    double distance=0;
                    for(size_t k=1;k<values.size();++k)distance+=std::abs(values[k]-values[k-1]);
                    double left=distance*phase;
                    for(size_t k=1;k<values.size();++k){
                        double len=std::abs(values[k]-values[k-1]);
                        if(len>0&&(left<=len||k+1==values.size())){
                            index=k-1;f=std::clamp(left/len,0.,1.);break;
                        }
                        left-=len;
                    }
                    untilChange=0;
                }
                hold(discrete || values[index]==values[index+1]);
                const double sample=std::lerp(values[index],values[index+1],f);
                auto last=std::find_if(starts.begin(),starts.end(),[&](auto v){return v.first==key;});
                if(last==starts.end()){
                    starts.emplace_back(key,start);
                    a.numeric.emplace_back(key,sample);
                }else if(last->second<=start){
                    last->second=start;
                    for(auto& v:a.numeric)if(v.first==key)v.second=sample;
                }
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
ExtraImageInfo read_svg(std::span<const Byte> bytes, Image *output, unsigned edge, std::uint64_t elapsed, bool* animated,SvgAssets* assets,const SvgViewport* region) {
    Timeline timeline{double(elapsed),{},false};
    std::string joinedStyles;
    const bool dense=assets&&assets->krita;
    need(bytes.size() <= (dense?12u:8u) * 1024 * 1024);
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
    Definitions defs(output?input:S{},dense);
    unsigned stops=0;
    struct Instance{ S xml,rest;size_t depth; };
    std::vector<Instance> instances;
    ExtraImageInfo info;
    unsigned tags = 0, vertices = assets&&assets->document ? 2500000 : 200000;
    Image dummy;
    Canvas canvas{output ? *output : dummy,{}};
    Attributes rootSelector;
    S backgroundColor,inlineBackground;
    Gradient* activeGradient=nullptr;
    Surface spare;
    std::uint64_t layerBytes=0;
    auto close=[&](){
        auto fx=std::move(stack.back().effect);
        stack.pop_back();
        if(!fx)return;
        auto &im=canvas.im;
        const auto bytes=im.pixels.size();
        if(fx->parent){
            // Reuse one zeroed surface across sibling opacity groups. All
            // drawing, blending and clearing is charged to the frame budget.
            const auto area=canvas.painted;
            canvas.painted=*fx->parent;
            if(area.x0<area.x1 && area.y0<area.y1){
                const auto rowBytes=size_t(area.x1-area.x0)*4;
                // One fused BGRA blend and one clear per touched pixel.
                canvas.charge(2ull*(area.x1-area.x0)*(area.y1-area.y0));
                canvas.painted.include(area.x0,area.y0,area.x1,area.y1);
                for(auto y=area.y0;y<area.y1;++y){
                    const size_t off=(size_t(y)*im.width+area.x0)*4;
                    auto row=std::span(im.pixels).subspan(off,rowBytes);
                    composite(std::span(fx->background).subspan(off,rowBytes),row,fx->opacity);
                    std::fill(row.begin(),row.end(),0);
                }
            }
            spare=std::move(im.pixels);
            im.pixels=std::move(fx->background);
            layerBytes-=bytes;
            return;
        }
        // Filters and masks can affect pixels outside their source geometry.
        canvas.painted.include(0,0,im.width,im.height);
        if(!fx->filter.empty())filter_layer(canvas,defs,fx->filter,fx->matrix,fx->background,assets && assets->lottie);
        if(!fx->mask.empty()){
            // Run the mask through the same renderer and work limits as
            // the subject. Only local references may enter the stack.
            need(instances.size()<16 && layerBytes+bytes<=192*1024*1024);
            Attributes attr;
            auto xml=local_effect(canvas,defs,fx->mask,"mask",attr);
            fx->mask=fx->filter={};
            if(!timeline.css.empty()){
                canvas.charge(timeline.css.size());
                cascade(attr,"mask",timeline.css,{},nullptr);
                attr.style();
            }
            auto vars=resolve(attr,stack.empty()?Variables{}:stack.back().style.variables);
            auto mode=fx->maskMode;
            if(mode.empty()||mode=="match-source")mode=attr.get("mask-type","luminance");
            need(mode=="alpha"||mode=="luminance");
            fx->alpha=mode=="alpha";
            fx->linear=!fx->alpha&&attr.get("color-interpolation")=="linearRGB";
            fx->inverse=assets&&assets->lottie&&attr.get("data-invert")=="1";
            fx->bounds=Region::bounds(im);
            fx->maskRegion=attr;
            Style mask;
            mask.variables=std::move(vars);
            mask.matrix=fx->matrix;
            auto units=attr.get("maskContentUnits","userSpaceOnUse");
            if(units=="objectBoundingBox"){
                auto b=fx->bounds;
                mask.normalized=true;
                mask.matrix={double(b.w),0,0,double(b.h),double(b.x),double(b.y)};
            }else need(units=="userSpaceOnUse");
            mask.set(attr);
            // The parent mask opacity attenuates the completed mask once.
            // Multiplying every overlapping child would create bright seams.
            fx->maskOpacity=unsigned(std::clamp(mask.opacity,0.,1.)*255+.5);
            mask.opacity=1;
            if(!spare.empty())Surface{}.swap(spare);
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
            canvas.charge(bytes/4);
            for(size_t i=0;i<bytes;i+=4){
                auto q=im.pixels.data()+i;
                unsigned l=fx->alpha?255:(54*q[2]+183*q[1]+19*q[0]+128)/256;
                if(fx->linear){
                    static const auto linear=[]{
                        std::array<double,256> lut{};
                        for(size_t j=0;j<lut.size();++j){
                            double v=j/255.;
                            lut[j]=255*(v<=.04045?v/12.92:std::pow((v+.055)/1.055,2.4));
                        }
                        return lut;
                    }();
                    l=unsigned(.2126*linear[q[2]]+.7152*linear[q[1]]+.0722*linear[q[0]]+.5);
                }
                auto &a=fx->subject[i+3];
                const unsigned coverage=(l*q[3]*fx->maskOpacity+127)/255;
                a=Byte((a*(fx->inverse?65025-coverage:coverage)+32512)/65025);
            }
            im.pixels.swap(fx->subject);
            layerBytes-=bytes;
        }
        if(fx->clip)
            for(size_t i=3;i<bytes;i+=4)
                im.pixels[i]=Byte(im.pixels[i]*fx->opacity*((*fx->clip)[i/4]/255.)+.5);
        composite(fx->background,im.pixels,fx->clip?1.:fx->opacity);
        im.pixels.swap(fx->background);
        layerBytes-=bytes;
    };
    for (;;) {
        if(region&&region->stop.stop_requested())throw std::runtime_error("Cancelled");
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
        need(take(input, "<"));
        if(dense&&input.starts_with("stop "))need(++stops<=131072);
        else need(++tags<=32000);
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
        if(motion_tag(tag)&&!stack.empty()&&container_tag(stack.back().tag)){
            // Already evaluated from the container's indexed child list.
            if(!leaf)motionBody(input,tag);
            continue;
        }
        if(tag=="inkscape:grid"||tag=="sodipodi:guide"||tag=="inkscape:perspective"){
            need(!stack.empty()&&leaf);continue;
        }
        if(tag=="sodipodi:namedview"){
            need(!stack.empty());
            if(!leaf)until(input,"</sodipodi:namedview>");
            continue;
        }
        if (tag == "metadata") {
            need(!stack.empty());
            if (!leaf)
                until(input, "</metadata>");
            continue;
        }
        if (tag=="pattern"||tag=="marker"||tag=="symbol"||tag == "clipPath" || tag=="filter" || tag=="mask" || (!stack.empty() && stack.back().tag == "defs" && tag != "linearGradient" &&
                                  tag != "radialGradient" && tag != "style" && tag != "title" && tag != "desc")) {
            need(!stack.empty() && tag != "script" && tag != "foreignObject");
            if (!leaf) {
                auto it = defs.nodes.find(a.get("id"));
                need(it != defs.nodes.end() && it->second.data() == start.data());
                input = start.substr(it->second.size());
            }
            continue;
        }
        // A link is a passive graphics container. No navigation or URL lookup.
        if(tag=="a"){
            auto link=clean(a.get("href",a.get("xlink:href")));
            need(link.empty()||link.starts_with("#")||link.starts_with("https://")||link.starts_with("http://"));
        }else if (tag != "image" && tag != "use" && tag!="linearGradient" && tag!="radialGradient")
            need(a.get("href").empty() && a.get("xlink:href").empty());
        if (tag == "title" || tag == "desc") {
            need(!stack.empty());
            if (!leaf)
                until(input, tag == "title" ? "</title>" : "</desc>");
            continue;
        }
        if(tag=="style"){
            need(!stack.empty()&&!leaf);
            auto sheet=clean(until(input,"</style>"));
            if(take(sheet,"<![CDATA[")){
                need(sheet.ends_with("]]>"));
                sheet.remove_suffix(3);
            }
            need(sheet.size()<=32768);
            if(timeline.css.empty())timeline.css=sheet;
            else if(!sheet.empty()){
                // Styles borrow declaration views. Never relocate earlier
                // declarations when a later style element is encountered.
                need(timeline.css.size()+1+sheet.size()<=32768);
                if(joinedStyles.empty()){joinedStyles.reserve(32768);joinedStyles=timeline.css;}
                joinedStyles+='\n';
                joinedStyles+=sheet;
                timeline.css=joinedStyles;
            }
            if(timeline.css.find("background-color")!=S::npos || timeline.css.find("--")!=S::npos){
                auto rule=rootSelector;
                cascade(rule,"svg",timeline.css);
                rule.style();
                stack.front().style.variables=resolve(rule,stack.front().style.variables);
                backgroundColor=rule.get("background-color",backgroundColor);
            }
            for (auto refs = timeline.css; refs.find("url(") != S::npos;) {
                until(refs, "url(");
                trim(refs);
                if(!refs.empty()&&(refs.front()==39||refs.front()==34))refs.remove_prefix(1);
                need(refs.starts_with("#"));
            }
            continue;
        }
        if (!timeline.css.empty()) {
            canvas.charge(timeline.css.size());
            cascade(a,tag,timeline.css,stack.empty()?S{}:stack.back().tag,stack.empty()?nullptr:&stack.back().style);
        }
        a.style();
        auto variables=resolve(a,stack.empty()?Variables{}:stack.back().style.variables);
        if(!stack.empty()){
            auto parent=stack.back().tag;
            if((parent=="linearGradient"||parent=="radialGradient")&&(tag=="midPointStop"||tag=="a:midPointStop")){
                need(leaf);continue;
            }
            if(tag=="defs"||tag=="linearGradient"||tag=="radialGradient"){
                need(!activeGradient&&stack.size()<64&&(parent=="svg"||parent=="g"||parent=="defs"));
                if(tag!="defs"){
                    auto id=a.get("id");
                    need(!id.empty()&&id.size()<=256&&canvas.gradients.size()<1024);
                    auto ref=a.get("href",a.get("xlink:href"));
                    S inheritedStops;
                    for(unsigned depth=0;!ref.empty();++depth){
                        need(depth<16);
                        auto xml=defs.find(ref);
                        canvas.charge(xml.size());
                        need(take(xml,"<"));auto baseTag=name(xml);
                        need(baseTag=="linearGradient"||baseTag=="radialGradient");
                        bool simple=false;auto base=attributes(xml,simple);
                        for(auto [key,v]:base.entries)
                            if(key!="id"&&key!="href"&&key!="xlink:href"&&a.get(key).empty())a.add(key,v);
                        if(!simple&&inheritedStops.empty())inheritedStops=clean(xml.substr(0,xml.rfind("</")));
                        ref=base.get("href",base.get("xlink:href"));
                    }
                    auto [it,ok]=canvas.gradients.try_emplace(id,a,tag=="radialGradient",canvas.viewWidth,canvas.viewHeight);
                    need(ok);
                    if(leaf||clean(input.substr(0,std::min<size_t>(input.size(),256))).starts_with("</")){
                        while(!inheritedStops.empty()){
                            if(take(inheritedStops,"<!--")){until(inheritedStops,"-->");trim(inheritedStops);continue;}
                            if(take(inheritedStops,"<a:midPointStop")||take(inheritedStops,"<midPointStop")){
                                bool single=false;attributes(inheritedStops,single);need(single);trim(inheritedStops);continue;
                            }
                            need(take(inheritedStops,"<stop"));
                            bool stopLeaf=false;auto stop=attributes(inheritedStops,stopLeaf);
                            if(!timeline.css.empty()){
                                canvas.charge(timeline.css.size());
                                cascade(stop,"stop",timeline.css,tag);
                            }
                            stop.style();
                            it->second.stop(stop,dense);
                            if(!stopLeaf)until(inheritedStops,"</stop>");
                            trim(inheritedStops);
                        }
                    }
                    if(!leaf)activeGradient=&it->second;
                }
                if(!leaf)stack.push_back({tag,{}});
                continue;
            }
            if(tag=="stop"){
                need(activeGradient!=nullptr);
                activeGradient->stop(a,dense);
                if(!leaf){trim(input);need(take(input,"</stop>"));}
                continue;
            }
        }
        Style style;
        if (stack.empty()) {
            need(info.format.empty() && tag == "svg");
            for(auto key:{"id","class"})
                if(auto value=a.get(key);!value.empty())rootSelector.add(key,value);
            inlineBackground=a.get("background-color");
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
            timeline.viewOffset={x,y};
            timeline.viewExtent={w,h};
            if (edge && edge < std::max(width, height)) {
                double ratio = double(edge) / std::max(width, height);
                width = std::max(1u, unsigned(width * ratio + .5));
                height = std::max(1u, unsigned(height * ratio + .5));
            }
            unsigned left=0,top=0;
            if(region){
                width=region->pageWidth;height=region->pageHeight;
                left=region->x;top=region->y;
                need(width<=1048576&&height<=1048576&&left<width&&top<height&&
                     region->width&&region->height&&region->width<=width-left&&region->height<=height-top&&
                     std::uint64_t(region->width)*region->height<=16u*1024*1024);
            }
            auto rw=region?region->width:width,rh=region?region->height:height;
            *output = {rw, rh, std::vector<Byte>(std::size_t(rw) * rh * 4)};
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
            style.matrix.append({sx, 0, 0, sy, (width - w * sx)*alignX - x*sx-left, (height - h * sy)*alignY - y*sy-top});
        } else {
            need(stack.back().tag == "g" || stack.back().tag == "svg" || stack.back().tag=="a");
            need(tag != "svg");
            style = stack.back().style;
        }
        timeline.animatedFill.clear();timeline.animatedStroke.clear();timeline.animatedGeometry.clear();
        timeline.apply(a,tag,input,leaf,style.matrix,vertices,defs,start.data());
        if(!timeline.animatedFill.empty())a.add("fill",timeline.animatedFill);
        if(!timeline.animatedStroke.empty())a.add("stroke",timeline.animatedStroke);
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
        auto pivot=a.get("transform-origin");
        if(!pivot.empty()&&!a.get("transform").empty()&&a.get("transform-box","view-box")=="view-box"){
            auto [x,y]=transform_origin(pivot,timeline.viewOffset,timeline.viewExtent);
            style.matrix.append({1,0,0,1,x,y});
            style.set(a);
            style.matrix.append({1,0,0,1,-x,-y});
        }else style.set(a);
        style.variables=std::move(variables);
        style.nodeId=a.get("id");style.classes=a.get("class");
        if (auto ref = a.get("clip-path", "none"); ref != "none" && !style.hidden)
            clip(canvas, style, ref, defs, vertices, assets && assets->document);
        std::unique_ptr<Effect> effect;
        auto filter=a.get("filter","none"), mask=a.get("mask-image",a.get("mask","none"));
        if(mask.starts_with("url(")){
            auto close=mask.find(')');
            if(close!=S::npos){
                auto mode=clean(mask.substr(close+1));
                if(mode=="alpha"||mode=="luminance"){
                    a.add("mask-mode",mode);
                    mask=mask.substr(0,close+1);
                }
            }
        }
        if (!style.hidden && (filter != "none" || mask != "none" ||
                              ((!assets || !assets->lottie || a.get("data-isolate")=="1") && (tag=="g"||tag=="a") && style.opacity > 0 && style.opacity < 1))) {
            auto &pixels=canvas.im.pixels;
            layerBytes+=pixels.size();
            need(layerBytes<=192*1024*1024);
            effect=std::make_unique<Effect>();
            effect->matrix=style.matrix;
            effect->opacity=std::exchange(style.opacity,1.);
            effect->clip=std::move(style.clip);
            if(filter!="none")effect->filter=filter;
            if(mask!="none"){
                effect->mask=mask;
                effect->maskMode=a.get("mask-mode");
            }
            effect->background=std::move(pixels);
            const bool local=assets && assets->lottie && filter=="none" && mask=="none" && !effect->clip;
            if(local)effect->parent=std::exchange(canvas.painted,Painted{});
            if(local && spare.size()==effect->background.size())pixels=std::move(spare);
            else{
                if(!spare.empty())Surface{}.swap(spare);
                canvas.charge(effect->background.size());
                pixels.assign(effect->background.size(),0);
            }
        }
        if (tag == "use") {
            if (!leaf) {
                trim(input);
                need(take(input, "</use>"));
            }
            auto xml = defs.find(a.get("href", a.get("xlink:href")));
            if(take(xml,"<symbol")){
                bool simple=false;auto symbol=attributes(xml,simple);need(!simple);
                xml=xml.substr(0,xml.rfind("</"));
                auto view=symbol.get("viewBox");
                if(!view.empty()){
                    double x=number(view),y=number(view),w=number(view),h=number(view);
                    need(w>0&&h>0);
                    double scale=std::min(a.value("width",w)/w,a.value("height",h)/h);
                    style.matrix.append({1,0,0,1,a.value("x"),a.value("y")});
                    style.matrix.append({scale,0,0,scale,-x*scale,-y*scale});
                    a.numeric.insert(a.numeric.begin(),{{"x",0},{"y",0}});
                }
                style.set(symbol);
            }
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
        if(tag=="image"&&!style.hidden)embedded(canvas,a,style,assets);
        else if (tag != "g" && tag != "a" && tag != "svg" && !style.hidden) {
            Geometry g{style.matrix, {}, vertices};
            if(tag=="text"){
                if(!leaf){
                    auto text=until(input,"</text>");
                    auto first=[](S s,double fallback){
                        if(s.empty())return fallback;
                        return length(s.substr(0,s.find_first_of(", \r\n\t")));
                    };
                    double pen=first(a.get("x"),0),baseline=first(a.get("y"),0);
                    unsigned runs=0;
                    struct Span{Style style;Attributes attr;};
                    std::vector<Span> spans{{style,a}};
                    while(!text.empty()){
                        need(++runs<=1024);
                        if(take(text,"<!--")){until(text,"-->");continue;}
                        if(take(text,"</tspan>")){need(spans.size()>1);spans.pop_back();continue;}
                        bool path=take(text,"<textPath");
                        if(path||take(text,"<tspan")){
                            bool simple=false;auto span=attributes(text,simple);
                            if(!timeline.css.empty()){canvas.charge(timeline.css.size());cascade(span,path?"textPath":"tspan",timeline.css,spans.size()>1?"tspan":"text",&spans.back().style);}
                            span.style();Style run=spans.back().style;
                            run.variables=resolve(span,run.variables);
                            run.set(span);
                            run.nodeId=span.get("id");run.classes=span.get("class");
                            if(!simple){
                                if(path){
                                    auto part=clean(until(text,"</textPath>"));

                                    text_on_path(canvas,defs,part,span,run,vertices);
                                }else{
                                    need(spans.size()<32);spans.push_back({run,span});
                                    baseline=first(span.get("y"),baseline);
                                    pen=first(span.get("x"),pen);
                                }
                            }
                        }else{
                            auto len=std::min(text.size(),text.find('<'));need(len>0);
                            auto part=text.substr(0,len);
                            if(part.find_first_of("\r\n")!=S::npos)part=clean(part);
                            auto &run=spans.back();
                            Geometry piece{run.style.matrix,{},vertices};
                            pen=lettering(piece,part,run.attr,run.style,pen,baseline);
                            canvas.draw(piece,run.style);
                            text.remove_prefix(len);
                        }
                    }
                    need(spans.size()==1);
                }
                leaf=true;
            }else if(tag=="path" && assets && assets->document && !a.get("data-outline").empty()){
                auto ref=a.get("data-outline");
                unsigned idx=0;
                auto code=::cpv::read_number(ref.data(),ref.data()+ref.size(),idx);
                need(code.ec==std::errc()&&idx<assets->outlines.size());
                auto& glyph=assets->outlines[idx];
                const auto& m=style.matrix;
                auto dx=glyph.extent*(std::abs(m.a)+std::abs(m.c));
                auto dy=glyph.extent*(std::abs(m.b)+std::abs(m.d));
                if(m.e+dx>=0&&m.f+dy>=0&&m.e-dx<=canvas.im.width&&m.f-dy<=canvas.im.height)
                    g.cached(glyph.commands,*assets);
            }else if(tag=="path"&&assets&&!assets->lottie)
                g.cached(a.get("d"),*assets);
            else g.shape(tag, a);
            for(auto id:{style.fill_id,style.stroke_id})prepare_tile(canvas,defs,g,style,id);
            canvas.draw(g, style);
            markers(canvas,defs,g,style,vertices);
            for(auto id:{style.fill_id,style.stroke_id}){
                auto it=canvas.gradients.find(id);
                if(it!=canvas.gradients.end()&&it->second.tile.width)canvas.gradients.erase(it);
            }
        }
        if (!leaf || effect) {
            need(stack.size() < 64);
            stack.push_back({tag, style,std::move(effect)});
            if(leaf)close();
        }
    }
    need(stack.empty() && !info.format.empty());
    // Paint the CSS canvas behind the final surface, outside the root
    // viewBox and effects. Keep transparent SVGs on the zero-cost path.
    if(!inlineBackground.empty())backgroundColor=inlineBackground;
    if(output && !backgroundColor.empty()){
        Color bg{};
        try{bg=color(backgroundColor);}
        catch(const std::runtime_error&){ /* Ignore invalid CSS colours. */ }
        if(bg[3]){
            auto &pixels=output->pixels;
            canvas.charge(pixels.size());
            for(size_t i=0;i<pixels.size();i+=4){
                const unsigned a=pixels[i+3];
                if(a==255)continue;
                const unsigned t=bg[3]*(255-a),sum=a*255+t;
                for(unsigned k=0;k<3;++k)
                    pixels[i+k]=Byte((pixels[i+k]*a*255+bg[k]*t+sum/2)/sum);
                pixels[i+3]=Byte((sum+127)/255);
            }
        }
    }
    if(animated)*animated=timeline.active;
    if(assets&&animated)assets->unchangedUntil=timeline.unchangedUntil;
    return info;
}
Image SvgPage::draw(unsigned edge,const SvgViewport* region){
    Image result;
    std::string filtered;
    std::string_view source=markup;
    if(region && assets.document && originalWidth && originalHeight && !text.empty()){
        // Document pages use xMidYMid meet. Preserve group boundaries,
        // state and clipping. Skip offscreen glyphs, fills and placed images.
        double scale=std::min(double(region->pageWidth)/originalWidth,double(region->pageHeight)/originalHeight);
        double x=(region->pageWidth-originalWidth*scale)*.5-region->x;
        double y=(region->pageHeight-originalHeight*scale)*.5-region->y;
        std::size_t start=0;
        for(const auto& run:text){
            if(region->stop.stop_requested())throw std::runtime_error("Cancelled");
            if(x+run.right*scale < -1 || x+run.left*scale > region->width+1. ||
               y+run.bottom*scale < -1 || y+run.top*scale > region->height+1.){
                need(run.begin>=start&&run.end<=markup.size()&&run.begin<run.end);
                filtered.append(markup,start,run.begin-start);
                start=run.end;
            }
        }
        if(start){
            filtered.append(markup,start);
            source=filtered;
        }
    }
    read_svg({reinterpret_cast<const Byte*>(source.data()),source.size()},&result,edge,0,nullptr,&assets,region);
    return result;
}
bool SvgPlayback::advance(){
    Image next;
    if(!active_)return false;
    unchanged_=double((index_+1)*40)<assets_.unchangedUntil;
    if(unchanged_){++index_;return true;}
    read_svg(bytes_,&next,0,(index_+1)*40,&active_,&assets_);
    image_=std::move(next);
    ++index_;
    return true;
}
} // namespace cpv
