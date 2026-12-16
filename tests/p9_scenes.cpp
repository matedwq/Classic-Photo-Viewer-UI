// P9.2 native test scenes. No image files, OS drawing calls or SVG parser.
#include "ui_vector.hpp"
#include "p9_landscape.hpp"
#include "p9_toolbar_study.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>
namespace cpv::study {
namespace {
using vg::Point;
using vg::Color;
using vg::Byte;
Byte byte(double v) { return Byte(std::clamp(v+.5,0.,255.)); }
Color rgb(Paint p,double opacity) {
    return {Byte(p>>16),Byte(p>>8),Byte(p),byte(255*opacity)};
}
vg::Paint brush(Paint p,double opacity,vg::Bounds box) {
    if (p<none) return vg::Paint(rgb(p,opacity));
    for (const auto& g:gradients) if (g.id==p) {
        std::vector<vg::Stop> stops;
        for (unsigned i=0;i<g.count;++i)
            stops.push_back({g.stops[i].offset,rgb(g.stops[i].rgb,opacity)});
        const double w=box.right-box.left,h=box.bottom-box.top;
        if (g.radius>0) return vg::Paint::radial(
            {box.left+g.cx*w,box.top+g.cy*h},{g.radius*w,g.radius*h},stops);
        return vg::Paint::linear({box.left,box.top},{box.left,box.bottom},stops);
    }
    throw std::logic_error("unregistered brush");
}
vg::Path pathFor(const Shape& shape,double sx,double sy) {
    auto project=[=](Point p) {
        return Point{(shape.mirror?shape.mirror-p.x:p.x)*sx,p.y*sy};
    };
    Point here{},start{};
    vg::Path path;
    for (unsigned i=0;i<shape.count;++i) {
        const auto& command=shape.path[i];
        const auto& a=command.args;
        Point p{a[0],a[1]},q{a[2],a[3]};
        switch (command.op) {
        case move: path.move(project(start=here=p)); break;
        case line: path.line(project(here=p)); break;
        case horizontal: here.x=a[0]; path.line(project(here)); break;
        case vertical: here.y=a[0]; path.line(project(here)); break;
        case quad: path.quadratic(project(p),project(here=q)); break;
        case cubic: path.cubic(project(p),project(q),project(here={a[4],a[5]})); break;
        case relativeArc:
        case arc: {
            if (a[2]!=0) throw std::logic_error("rotated arc");
            here=command.op==arc?Point{a[5],a[6]}:Point{here.x+a[5],here.y+a[6]};
            path.arc({a[0]*sx,a[1]*sy},a[3]!=0,(a[4]!=0)^(shape.mirror!=0),project(here));
            break;
        }
        case close: path.close(); here=start; break;
        case circle: path.ellipse(project(p),{a[2]*sx,a[2]*sy}); break;
        case roundRect:
            path.rectangle({a[0]*sx,a[1]*sy,(a[0]+a[2])*sx,(a[1]+a[3])*sy},a[4]*sx);
            break;
        }
    }
    return path;
}
} // namespace

Image toolbarScene(int w,int h) {
    vg::Canvas target(w,h,4);
    double sx=double(w)/width,sy=double(h)/height;
    for (const auto& shape:shapes) {
        auto path=pathFor(shape,sx,sy);
        const auto box=path.bounds();
        if (shape.fill!=none)
            target.fill(path,brush(shape.fill,shape.opacity,box),
                        shape.evenOdd?vg::Rule::evenOdd:vg::Rule::nonzero);
        if (shape.stroke!=none)
            target.stroke(path,brush(shape.stroke,shape.opacity,box),shape.width*(sx+sy)*.5);
    }
    return target.resolve();
}

namespace {
// The approved third study uses quadratic color fields for its corners.
struct RGB {
    double b,g,r;
    RGB operator+(RGB other) const { return {b+other.b,g+other.g,r+other.r}; }
    RGB operator*(double s) const { return {b*s,g*s,r*s}; }
};
struct Pixel { RGB color; double opacity=1; };
double sat(double x) { return std::clamp(x,0.,1.); }

// Signed distance to the four corner brackets, in 256-unit design space.
double cropmark(double x,double y) {
    const double u=std::min(x,255-x),v=std::min(y,253-y);
    if (u>78.6 && v<40.9) return 1.25-std::hypot(78.6-u,40.25-v);
    if (v>99.6 && u<19.9) return 1.25-std::hypot(19.25-u,99.6-v);
    if (u<20 && v<41) return 2-std::hypot(20-u,41-v);
    return std::min({u-18,v-39,(120.6-u-v)*.70710678,std::max(40-u,61-v)});
}
Pixel layer(double x,double y,RGB terrain) {
    const double d=cropmark(x,y);
    if (d>=0) {
        constexpr RGB colors[4][6]={
        {{213.54,155.24,99.27},{33.57,34.93,34.27},{59.95,55.54,49.51},{-114.59,-112.52,-107.40},{-32.66,-34.45,-33.65},{-92.28,-85.49,-75.61}},
        {{224.39,166.19,109.38},{4.90,3.60,2.25},{-34.13,-36.37,-35.30},{82.02,77.58,76.50},{-16.38,-14.28,-12.09},{-55.36,-43.70,-38.34}},
        {{205.31,146.84,91.09},{-65.89,-54.12,-49.63},{83.55,77.67,75.53},{66.74,50.90,44.05},{1.33,-1.39,-0.83},{-79.80,-71.60,-70.46}},
        {{155.17,104.18,51.66},{55.53,48.89,49.39},{103.13,86.99,82.10},{-13.71,-10.74,-18.00},{4.73,3.65,-0.73},{-29.42,-20.41,-20.43}},
        };
        const auto& z=colors[(x>=128)+(y>=127)*2];
        const double a=(std::min(x,255-x)-18)/64,b=(std::min(y,253-y)-39)/64;
        const RGB c=z[0]+z[1]*a+z[2]*b+z[3]*(a*b)+z[4]*(a*a)+z[5]*(b*b);
        const double f=sat((x+y-99)/181);
        if (d<1) return {{208-27*f,154-28*f,77-28*f}};
        if (d<2) return {c*.84+RGB{255,255,255}*.16};
        return {c};
    }
    const double outer=std::min({x-25,230-x,y-46,208-y});
    const double inner=std::min({x-37,218-x,y-58,195-y});
    const double shadow=.29*sat(1+cropmark(x-.85,y-1.10)*.52)*sat(1+d*.25);
    if (outer<0) {
        const double dist=std::min({x-25.75,230.75-x,y-46.75,209-y});
        const double alpha=.53*sat((dist+3.45)/4.4);
        return {{0,0,0},1-(1-alpha)*(1-shadow)};
    }
    RGB c=terrain;
    if (inner<0) {
        const double a=sat((x+y-151)/230),l=254-20*a;
        c={l-2*a,l-a,l};
        if (outer<1 && y>=47) c=c*.94;
        if (outer>=1 && outer<2) c={255,255,255};
        if (-inner<1) c={244,244,244};
    } else if (inner<1) {
        c=x>=217?RGB{215,189,153}:RGB{187,151,111};
    }
    return {c*(1-shadow)};
}
} // namespace

Image iconScene(int size) {
    const int grid=size>512?3:size>256?4:size>160?6:10;
    vg::Canvas target(size,size,grid);
    const double unit=size/512.;
    std::vector<vg::Vertex> v;
    std::vector<vg::Triangle> t;
    v.reserve(std::size(landscape::points));
    t.reserve(std::size(landscape::geometry));
    for (auto p:landscape::points) v.push_back({{p.x2*unit,p.y2*unit},{p.r,p.g,p.b,255}});
    for (auto f:landscape::geometry) t.push_back({f.a,f.b,f.c});
    target.mesh(v,t);
    target.shade([=](Point p,Color prior) {
        const double x=p.x*256/size,y=p.y*256/size;
        if (x>41 && x<214 && y>62 && y<191 && prior.a!=255)
            throw std::logic_error("gap in landscape mesh");
        const auto s=layer(x,y,{double(prior.b),double(prior.g),double(prior.r)});
        return Color{byte(s.color.r),byte(s.color.g),byte(s.color.b),byte(255*s.opacity)};
    });
    return target.resolve();
}
} // namespace cpv::study
