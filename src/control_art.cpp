#include "ui_vector.hpp"
#include "controls.hpp"
#include "toolbar_shapes.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>
namespace cpv::artwork {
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
} // namespace cpv::artwork

namespace cpv::artwork {
Image alternate(int dpi) {
    const auto layout=toolbar::panel_layout(dpi>=120);
    const auto w=controls::scaled(layout.width,dpi,dpi>=120?120:96);
    const auto h=controls::scaled(layout.height,dpi,dpi>=120?120:96);
    const auto box=controls::region(layout,1,w,h);
    vg::Canvas c(box.width,box.height,4);
    const double sx=box.width/33.,sy=box.height/31.;
    auto p=[=](double x,double y){return Point{x*sx,y*sy};};
    const vg::Stop stops[]={{0,{22,142,237}},{.43,{7,89,188}},{1,{38,49,142}}};
    auto ink=vg::Paint::linear(p(0,7),p(0,24),stops);
    c.fill(vg::Path{}.rectangle({0,0,double(box.width),double(box.height)}),Color{233,237,240});
    vg::Path corners;
    for (int dx:{-1,1}) for (int dy:{-1,1}) {
        const double x=16.5+dx*9,y=15.5+dy*8;
        corners.move(p(x-dx*6,y)).line(p(x,y)).line(p(x,y-dy*6));
    }
    c.stroke(corners,Color{255,255,255},3.6*sx);
    c.stroke(corners,ink,2.6*sx);
    c.stroke(vg::Path{}.rectangle({12*sx,12*sy,21*sx,19*sy}),ink,2*sx);
    return c.resolve();
}
Image pictogram(controls::Symbol id,int dpi) {
    using S=controls::Symbol;
    const auto side=controls::side(id);
    const int n=controls::scaled(side,dpi);
    vg::Canvas c(n,n,4);
    const Color ink{42,101,151},white{255,255,255};
    if (id==S::copy) {
        // A single coverage mask works over all button colors.
        const double stroke=std::max(1.,std::round(n/12.));
        const double a=stroke*.5,b=n-a,offset=std::round(n*.25);
        c.stroke(vg::Path{}.move({a+offset,a+offset}).line({a+offset,a+stroke})
            .quadratic({a+offset,a},{a+offset+stroke,a}).line({b-stroke,a})
            .quadratic({b,a},{b,a+stroke}).line({b,b-offset-stroke})
            .quadratic({b,b-offset},{b-stroke,b-offset}).line({b-offset,b-offset}),ink,stroke);
        c.stroke(vg::Path{}.rectangle({a,a+offset,b-offset,b},stroke),ink,stroke);
    } else if(id==S::complete || id==S::done) {
        const double r=n*.42,w=std::max(1.,n*.08);
        const Color color=id==S::complete?Color{0,128,0}:ink;
        c.stroke(vg::Path{}.circle({n*.5,n*.5},r),color,w);
        c.stroke(vg::Path{}.move({n*.27,n*.5}).line({n*.44,n*.68}).line({n*.73,n*.32}),color,w);
    } else if(id==S::spinner) {
        for(unsigned i=0;i<8;++i) {
            const double angle=i*3.141592653589793/4;
            c.fill(vg::Path{}.circle({n*(.5+.35*std::cos(angle)),n*(.5+.35*std::sin(angle))},n*.083),
                   Color{Byte(i),0,0});
        }
    } else {
        const double z=n/16.;
        auto p=[=](double x,double y){return Point{x*z,y*z};};
        if(id==S::properties || id==S::photoLarge) {
            c.stroke(vg::Path{}.rectangle({2.5*z,2.5*z,13.5*z,13.5*z}),ink,z);
            c.fill(vg::Path{}.circle(p(5.5,5.5),1.15*z),ink);
            c.stroke(vg::Path{}.move(p(2.5,12)).line(p(5.5,9)).line(p(7,10.5))
                .line(p(10,7)).line(p(13.5,11.5)),ink,z);
        } else {
            vg::Path paper;
            paper.move(p(2.5,1.5)).line(p(8.5,1.5)).line(p(11.5,4.5))
                .line(p(11.5,13.5)).line(p(2.5,13.5)).close();
            c.fill(paper,white);c.stroke(paper,ink,z);
            c.stroke(vg::Path{}.move(p(8.5,1.5)).line(p(8.5,4.5)).line(p(11.5,4.5)),ink,z);
            vg::Path hash;
            for(double x:{5.5,8.5})hash.move(p(x,5)).line(p(x,11));
            for(double y:{6.5,9.5})hash.move(p(4,y)).line(p(10,y));
            c.stroke(hash,ink,z);
            vg::Path badge;badge.circle(p(12,12),3.5*z);
            c.fill(badge,white);c.stroke(badge,ink,z);
            c.stroke(vg::Path{}.move(p(10.5,12)).line(p(11.5,13)).line(p(13.5,10.8)),ink,z);
        }
    }
    return c.resolve();
}
}
