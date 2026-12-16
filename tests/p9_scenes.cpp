// P9.2 native test scenes. No image files, OS drawing calls or SVG parser.
#include "ui_vector.hpp"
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
} // namespace cpv::study
