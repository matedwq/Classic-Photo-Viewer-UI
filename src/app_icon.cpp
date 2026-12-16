#include "app_icon.hpp"
#include "app_icon_mesh.hpp"
#include "ui_vector.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace cpv::app_icon {
namespace {
using vg::Point;
using vg::Color;
using vg::Byte;
Byte byte(double v) { return Byte(std::clamp(v+.5,0.,255.)); }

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
        static constexpr RGB colors[4][6]={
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

// The master has a one-unit rim. Below 64 px it would cover less than a
// quarter pixel. Snap both sides equally and keep a full pixel for each edge.
struct SmallFrame {
    int size, pad, top, left, inset, reach;
    explicit SmallFrame(int n)
        : size(n),pad((std::max(0,n-30)+4)/8),
          top((n*21+std::max(0,n-32)*3+50)/100),
          left(std::max(3,(n*12+std::max(0,n-32)*5+50)/100)),
          inset(1+(std::max(0,n-24)+2)/5),
          reach(std::max(4,(n*24+50)/100)) {}

    Color sample(Point p,Color terrain) const {
        const double u=std::min(p.x,size-p.x),v=std::min(p.y,size-p.y);
        const double d=std::min({u-pad,v-inset,(reach+inset+pad+.45-u-v)*.70710678,
                                 std::max(left-u,top-v)});
        if (d>=0) {
            if (d<.85) return {47,105,154};
            const double t=(p.x+p.y)/(2*size);
            return {byte(119-48*t),byte(181-52*t),byte(235-46*t)};
        }
        const double rim=std::min(u-left,v-top);
        const int border=std::max(2,(size+10)/20);
        if (rim < -border) return {0,0,0,0};
        if (rim < 1-border) return {137,147,156};
        if (rim < 0) return {250,251,253};
        return terrain;
    }
};

void landscapeMesh(vg::Canvas& target,int size,const SmallFrame& frame) {
    std::vector<vg::Vertex> vertices;
    std::vector<vg::Triangle> faces;
    vertices.reserve(std::size(landscape::points));
    faces.reserve(std::size(landscape::geometry));
    // The landscape spans [37,218] x [58,195] in the 256-unit master.
    const bool small=size<64;
    const double sx=small?(size-2*frame.left)/362.:size/512.;
    const double sy=small?(size-2*frame.top)/274.:size/512.;
    const double x0=small?frame.left-74*sx:0;
    const double y0=small?frame.top-116*sy:0;
    for (auto p:landscape::points)
        vertices.push_back({{x0+p.x2*sx,y0+p.y2*sy},{p.r,p.g,p.b,255}});
    for (auto f:landscape::geometry) faces.push_back({f.a,f.b,f.c});
    target.mesh(vertices,faces);
}
} // namespace

Image render(int size) {
    if (size<minimum || size>maximum) throw std::invalid_argument("unsupported app icon size");
    const int grid=size<=32?6:size<64?5:size<=128?4:size<=384?3:2;
    vg::Canvas target(size,size,grid);
    const SmallFrame frame(size);
    landscapeMesh(target,size,frame);
    if (size<64) {
        target.shade([&](Point p,Color prior){ return frame.sample(p,prior); });
    } else {
        const double unit=256./size;
        target.shade([unit](Point p,Color prior) {
            const double x=p.x*unit,y=p.y*unit;
            if (x>=46 && x<=209 && y>=67 && y<=186) return prior;
            const auto s=layer(x,y,{double(prior.b),double(prior.g),double(prior.r)});
            return Color{byte(s.color.r),byte(s.color.g),byte(s.color.b),byte(255*s.opacity)};
        });
    }
    return target.resolve();
}
} // namespace cpv::app_icon
