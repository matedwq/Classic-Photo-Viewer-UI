#include "ui_vector.hpp"
#include <algorithm>
#include <cmath>
#include <numbers>
#include <stdexcept>

namespace cpv::vg {
namespace {
constexpr double pi = std::numbers::pi;
constexpr double tolerance = .035;
constexpr int maxNodes = 16384;
constexpr double extent = 32768;
void require(bool ok) {
    if (!ok) throw std::invalid_argument("invalid UI vector geometry");
}
void validate(Point p) {
    require(std::abs(p.x)<=extent && std::abs(p.y)<=extent);
}
Point operator+(Point a, Point b) { return {a.x+b.x,a.y+b.y}; }
Point operator-(Point a, Point b) { return {a.x-b.x,a.y-b.y}; }
Point operator*(Point a, double s) { return {a.x*s,a.y*s}; }
double dot(Point a, Point b) { return a.x*b.x+a.y*b.y; }
double distance2(Point p, Point a, Point b) {
    const auto v=b-a;
    const double n=dot(v,v);
    const auto d=(p-a)-v*(n>0?std::clamp(dot(p-a,v)/n,0.,1.):0.);
    return dot(d,d);
}
Byte channel(double v) { return Byte(std::clamp(v+.5,0.,255.)); }
void over(Color& dst, Color src) {
    if (!src.a) return;
    if (src.a==255 || !dst.a) { dst=src; return; }
    const unsigned s=src.a*255, d=dst.a*(255-src.a), a=s+d;
    auto mix=[=](Byte x, Byte y) { return Byte((x*s+y*d+a/2)/a); };
    dst={mix(src.r,dst.r),mix(src.g,dst.g),mix(src.b,dst.b),Byte((a+127)/255)};
}
// First sample whose center is on or beyond a continuous edge.
int edge(double x) { return int(std::ceil(x-.5)); }
}

Paint::Paint(Color color) { stops_[0]={0,color}; }
void Paint::setStops(std::span<const Stop> stops) {
    require(stops.size()>=2 && stops.size()<=stops_.size());
    double previous=-1;
    for (auto s:stops) {
        require(s.position>=0 && s.position<=1 && s.position>previous);
        previous=s.position;
    }
    count_=stops.size();
    std::copy(stops.begin(),stops.end(),stops_.begin());
}
Paint Paint::linear(Point from, Point to, std::span<const Stop> stops) {
    validate(from); validate(to);
    const auto axis=to-from;
    const double n=dot(axis,axis);
    require(n>1e-16);
    Paint p(Color{});
    p.setStops(stops);
    p.kind_=Kind::linear;
    p.origin_=from;
    p.factor_=axis*(1/n);
    return p;
}
Paint Paint::radial(Point center, Point radii, std::span<const Stop> stops) {
    validate(center); validate(radii);
    require(radii.x>1e-8 && radii.y>1e-8);
    Paint p(Color{});
    p.setStops(stops);
    p.kind_=Kind::radial;
    p.origin_=center;
    p.factor_={1/radii.x,1/radii.y};
    return p;
}
Color Paint::sample(Point p) const {
    if (kind_==Kind::solid) return stops_[0].color;
    const auto d=p-origin_;
    const double t=kind_==Kind::linear?dot(d,factor_):
        std::hypot(d.x*factor_.x,d.y*factor_.y);
    if (t<=stops_[0].position) return stops_[0].color;
    for (std::size_t i=1;i<count_;++i) {
        const auto& l=stops_[i-1];
        const auto& h=stops_[i];
        if (t>h.position) continue;
        const double u=(t-l.position)/(h.position-l.position);
        const double m=(1-u)*l.color.a, n=u*h.color.a, alpha=m+n;
        if (alpha<=0) return {0,0,0,0};
        auto mix=[=](Byte a, Byte b){return channel((m*a+n*b)/alpha);};
        return {mix(l.color.r,h.color.r),mix(l.color.g,h.color.g),
                mix(l.color.b,h.color.b),channel(alpha)};
    }
    return stops_[count_-1].color;
}

void Path::append(Point p, bool start) {
    validate(p);
    require(nodes_.size()<maxNodes);
    nodes_.push_back({p,start});
}
Point Path::current() const {
    require(!nodes_.empty());
    return nodes_.back().p;
}
Path& Path::move(Point p) {
    append(p,true);
    closed_=false;
    first_=p;
    return *this;
}
Path& Path::line(Point p) {
    const auto prev=current();
    if (closed_) move(prev);
    append(p,false);
    return *this;
}
Path& Path::close() {
    const auto last=current();
    if (last.x!=first_.x || last.y!=first_.y) line(first_);
    closed_=true;
    return *this;
}
Bounds Path::bounds() const {
    auto p=current();
    Bounds b{p.x,p.y,p.x,p.y};
    for (auto n:nodes_) {
        b.left=std::min(b.left,n.p.x); b.right=std::max(b.right,n.p.x);
        b.top=std::min(b.top,n.p.y); b.bottom=std::max(b.bottom,n.p.y);
    }
    return b;
}
// Distance to the finite chord also catches collinear reversals and loops.
void Path::flatten(Point a, Point b, Point c, Point d, int depth) {
    if (depth>=16 || (distance2(b,a,d)<=tolerance*tolerance &&
                      distance2(c,a,d)<=tolerance*tolerance)) {
        line(d); return;
    }
    auto ab=(a+b)*.5,bc=(b+c)*.5,cd=(c+d)*.5;
    auto e=(ab+bc)*.5,f=(bc+cd)*.5,m=(e+f)*.5;
    flatten(a,ab,e,m,depth+1);
    flatten(m,f,cd,d,depth+1);
}
Path& Path::cubic(Point b, Point c, Point d) {
    validate(b); validate(c); validate(d);
    flatten(current(),b,c,d,0);
    return *this;
}
Path& Path::quadratic(Point b, Point c) {
    validate(b); validate(c);
    return cubic((current()+b*2)*(1./3),(c+b*2)*(1./3),c);
}
void Path::sweep(Point center, Point radii, double start, double angle, Point end) {
    const double r=std::max(radii.x,radii.y);
    const double step=2*std::acos(1-std::min(.25,tolerance/r));
    const int count=std::max(1,int(std::ceil(std::abs(angle)/step)));
    for (int i=1;i<count;++i) {
        const double a=start+angle*i/count;
        line({center.x+radii.x*std::cos(a),center.y+radii.y*std::sin(a)});
    }
    line(end);
}
Path& Path::arc(Point r, bool largeArc, bool clockwise, Point end) {
    const Point a=current();
    validate(r); validate(end);
    require(r.x>=0 && r.y>=0);
    if (a.x==end.x && a.y==end.y) return *this;
    if (r.x<1e-8 || r.y<1e-8) return line(end);
    const Point half=(a-end)*.5;
    Point u{half.x/r.x,half.y/r.y};
    double h=std::hypot(u.x,u.y);
    if (h<1e-12) return line(end);
    if (h>=1) {
        r=r*h;
        validate(r);
        u=u*(1/h); h=1;
    }
    const double f=(largeArc==clockwise?1:-1)*std::sqrt(std::max(0.,1-h*h))/h;
    const Point v{-u.y*f,u.x*f};
    const Point center=(a+end)*.5+Point{v.x*r.x,v.y*r.y};
    const double start=std::atan2(u.y-v.y,u.x-v.x);
    const double angle=2*std::asin(h);
    sweep(center,r,start,(clockwise?1:-1)*(largeArc?2*pi-angle:angle),end);
    return *this;
}
Path& Path::ellipse(Point c, Point r) {
    validate(c); validate(r);
    require(r.x>0 && r.y>0);
    validate(c+r); validate(c-r);
    move({c.x+r.x,c.y});
    sweep(c,r,0,pi/2,{c.x,c.y+r.y});
    sweep(c,r,pi/2,pi/2,{c.x-r.x,c.y});
    sweep(c,r,pi,pi/2,{c.x,c.y-r.y});
    sweep(c,r,1.5*pi,pi/2,first_);
    return close();
}
Path& Path::circle(Point c, double r) { return ellipse(c,{r,r}); }
Path& Path::rectangle(Bounds b, double r) {
    const auto [l,t,x,y]=b;
    validate({l,t}); validate({x,y});
    require(l<x && t<y && r>=0 && r<=extent);
    r=std::min({r,(x-l)*.5,(y-t)*.5});
    if (!r) return move({l,t}).line({x,t}).line({x,y}).line({l,y}).close();
    return move({l+r,t}).line({x-r,t}).arc({r,r},false,true,{x,t+r})
        .line({x,y-r}).arc({r,r},false,true,{x-r,y})
        .line({l+r,y}).arc({r,r},false,true,{l,y-r})
        .line({l,t+r}).arc({r,r},false,true,{l+r,t}).close();
}

Canvas::Canvas(int w, int h, int samples) : width_(w),height_(h),ss_(samples) {
    require(w>0 && w<=4096 && h>0 && h<=4096 && samples>=1 && samples<=10);
    const auto area=std::size_t(w)*h*samples*samples;
    require(area<=16*1024*1024);
    stride_=w*samples;
    pixels_.resize(area,Color{0,0,0,0});
    resetClip();
}
void Canvas::resetClip() { clip_={0,0,stride_,height_*ss_}; }
void Canvas::clip(Rect r) {
    auto x=[this](int i){return std::clamp(i,0,width_)*ss_;};
    auto y=[this](int i){return std::clamp(i,0,height_)*ss_;};
    clip_={x(r.left),y(r.top),x(r.right),y(r.bottom)};
    if (clip_.right<=clip_.left || clip_.bottom<=clip_.top) clip_={};
}
void Canvas::span(int y, int left, int right, const Paint& paint) {
    left=std::max(left,clip_.left);
    right=std::min(right,clip_.right);
    for (int x=left;x<right;++x)
        over(pixels_[y*stride_+x],paint.sample({(x+.5)/ss_,(y+.5)/ss_}));
}
void Canvas::fill(const Path& path, const Paint& paint, Rule rule) {
    struct Crossing { double x; int winding; };
    if (path.nodes_.empty() || clip_.left==clip_.right) return;
    const auto bounds=path.bounds();
    const int y0=std::max(clip_.top,edge(bounds.top*ss_));
    const int y1=std::min(clip_.bottom,edge(bounds.bottom*ss_));
    if (y1<=y0) return;
    std::vector<std::vector<Crossing>> rows(y1-y0);
    std::size_t crossings=0;
    auto add=[&](Point a, Point b) {
        const int direction=b.y>a.y?1:-1;
        if (direction<0) std::swap(a,b);
        const int top=std::max(y0,edge(a.y*ss_)),end=std::min(y1,edge(b.y*ss_));
        if (end<=top) return;
        crossings+=end-top;
        require(crossings<=2*1024*1024);
        for (int y=top;y<end;++y) {
            const double t=std::clamp((y+.5-a.y*ss_)/((b.y-a.y)*ss_),0.,1.);
            rows[y-y0].push_back({(a.x+(b.x-a.x)*t)*ss_,direction});
        }
    };
    Point first=path.nodes_.front().p,prev=first;
    for (auto node:path.nodes_) {
        if (node.begins) { add(prev,first); first=node.p; }
        else add(prev,node.p);
        prev=node.p;
    }
    add(prev,first);
    for (int y=y0;y<y1;++y) {
        auto& row=rows[y-y0];
        std::sort(row.begin(),row.end(),[](auto a,auto b){return a.x<b.x;});
        int winding=0,begin=0;
        for (auto c:row) {
            const int end=edge(c.x);
            if (rule==Rule::evenOdd?winding%2!=0:winding!=0) span(y,begin,end,paint);
            winding+=c.winding;
            begin=end;
        }
    }
}

void Canvas::stroke(const Path& path, const Paint& paint, double width) {
    require(width>=0 && width<=extent);
    if (!width || path.nodes_.empty()) return;
    const auto b=path.bounds();
    const double r=width*ss_*.5;
    const int l=std::max(clip_.left,edge(b.left*ss_-r));
    const int t=std::max(clip_.top,edge(b.top*ss_-r));
    const int right=std::min(clip_.right,edge(b.right*ss_+r));
    const int bottom=std::min(clip_.bottom,edge(b.bottom*ss_+r));
    if (l>=right || t>=bottom) return;
    const int pitch=right-l;
    std::vector<Byte> coverage(std::size_t(pitch)*(bottom-t));
    Point prev{};
    for (auto node:path.nodes_) {
        auto a=prev, z=node.p*ss_;
        prev=z;
        if (node.begins) continue;
        if (a.y>z.y) std::swap(a,z);
        const int begin=std::max(t,edge(a.y-r)),end=std::min(bottom,edge(z.y+r));
        for (int y=begin;y<end;++y) {
            double x0=a.x,x1=z.x;
            if (z.y>a.y) {
                auto at=[&](double v){
                    return a.x+(z.x-a.x)*std::clamp((v-a.y)/(z.y-a.y),0.,1.);
                };
                x0=at(y+.5-r); x1=at(y+.5+r);
            }
            const int from=std::max(l,edge(std::min(x0,x1)-r));
            const int to=std::min(right,edge(std::max(x0,x1)+r));
            for (int x=from;x<to;++x)
                if (distance2({x+.5,y+.5},a,z)<=r*r) coverage[(y-t)*pitch+x-l]=1;
        }
    }
    for (int y=t;y<bottom;++y) {
        const auto* row=coverage.data()+(y-t)*pitch;
        int x=l;
        while (x<right) {
            while (x<right && !row[x-l]) ++x;
            const int start=x;
            while (x<right && row[x-l]) ++x;
            span(y,start,x,paint);
        }
    }
}

namespace {
// Integer edge equations ensure adjacent faces use identical sample positions.
// At the coordinate limit, even two opposing cross products fit in int64.
using Fixed=std::int64_t;
struct Corner { Fixed x,y; Color color; };
Fixed side(Corner a, Corner b, Fixed x, Fixed y) {
    return (b.x-a.x)*(y-a.y)-(b.y-a.y)*(x-a.x);
}
bool accepts(Corner a, Corner b, Fixed s) {
    return s>0 || (!s && (a.y>b.y || (a.y==b.y && a.x<b.x)));
}
}
void Canvas::mesh(std::span<const Vertex> vertices, std::span<const Triangle> faces) {
    require(vertices.size()<=65536 && faces.size()<=131072);
    std::vector<Corner> points;
    points.reserve(vertices.size());
    for (auto v:vertices) {
        validate(v.p);
        points.push_back({std::llround(v.p.x*ss_*256),std::llround(v.p.y*ss_*256),v.color});
    }
    for (auto f:faces) require(std::max({f.a,f.b,f.c})<points.size());
    for (auto f:faces) {
        auto a=points[f.a],b=points[f.b],c=points[f.c];
        auto area=side(a,b,c.x,c.y);
        if (!area) continue;
        if (area<0) { std::swap(b,c); area=-area; }
        const int l=std::max(clip_.left,int(std::min({a.x,b.x,c.x})/256));
        const int t=std::max(clip_.top,int(std::min({a.y,b.y,c.y})/256));
        const int r=std::min(clip_.right,int(std::max({a.x,b.x,c.x})/256)+1);
        const int bottom=std::min(clip_.bottom,int(std::max({a.y,b.y,c.y})/256)+1);
        for (int y=t;y<bottom;++y) for (int x=l;x<r;++x) {
            const Fixed px=x*256+128,py=y*256+128;
            const auto u=side(b,c,px,py),v=side(c,a,px,py),w=area-u-v;
            if (!accepts(b,c,u) || !accepts(c,a,v) || !accepts(a,b,w)) continue;
            const double m=double(u)*a.color.a,n=double(v)*b.color.a,k=double(w)*c.color.a;
            const double total=m+n+k;
            if (total==0) continue;
            auto mix=[=](Byte i,Byte j,Byte h){return channel((m*i+n*j+k*h)/total);};
            over(pixels_[y*stride_+x],{mix(a.color.r,b.color.r,c.color.r),
                mix(a.color.g,b.color.g,c.color.g),mix(a.color.b,b.color.b,c.color.b),
                channel(total/double(area))});
        }
    }
}
Image Canvas::resolve() const {
    Image out{unsigned(width_),unsigned(height_),std::vector<Byte>(std::size_t(width_)*height_*4)};
    const unsigned samples=ss_*ss_;
    for (int y=0;y<height_;++y) for (int x=0;x<width_;++x) {
        unsigned a=0,r=0,g=0,b=0;
        for (int j=0;j<ss_;++j) {
            auto p=pixels_.data()+(y*ss_+j)*stride_+x*ss_;
            for (int i=0;i<ss_;++i) {
                const auto c=p[i];
                a+=c.a; r+=c.r*c.a; g+=c.g*c.a; b+=c.b*c.a;
            }
        }
        Byte* dst=out.pixels.data()+4*(y*width_+x);
        dst[3]=Byte((a+samples/2)/samples);
        if (!dst[3]) continue;
        dst[0]=Byte((b+a/2)/a); dst[1]=Byte((g+a/2)/a); dst[2]=Byte((r+a/2)/a);
    }
    return out;
}
} // namespace cpv::vg
