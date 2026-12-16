#pragma once
#include <algorithm>
#include <cmath>
#include <optional>
namespace cpv::zoom_model {
inline constexpr double maximum=16.0;
inline constexpr int steps=100;
inline double fit_bound(double f){return std::clamp(f,0.00001,1.0);}
inline double from_position(int position,double fit){
    fit=fit_bound(fit);
    position=std::clamp(position,0,steps);
    if(position==steps)return fit;
    if(position==0)return maximum;
    return fit*std::pow(maximum/fit,double(steps-position)/steps);
}
inline int to_position(double z,double fit){
    fit=fit_bound(fit);
    z=std::clamp(z,fit,maximum);
    return std::clamp(static_cast<int>(std::lround(steps*(1-std::log(z/fit)/std::log(maximum/fit)))),0,steps);
}
inline double apply_factor(double z,double factor,double fit){
    fit=fit_bound(fit);
    const auto next=std::clamp(z*factor,fit,maximum);
    return next<=fit*(1+1e-12)?fit:next;
}
// Integer raster geometry matches the GDI destination, but pan retains
// fractional precision across wheel events. No cumulative integer drift.
struct Point {double x{},y{};};
struct Rect {int left{},top{},right{},bottom{};};
struct Axis {
    int viewport{},extent{},base{};
    double low{},high{};
};
inline Axis axis(int viewport,unsigned pixels,double z){
    viewport=std::max(0,viewport);
    const int extent=std::max(1,int(std::min(100000000.0,pixels*z)));
    const int base=(viewport-extent)/2;
    if(extent<=viewport)return {viewport,extent,base,0,0};
    return {viewport,extent,base,double(viewport-extent-base),double(-base)};
}
inline double clamp_axis(const Axis& a,double pan){return std::clamp(pan,a.low,a.high);}
inline int origin(const Axis& a,double pan){
    return a.base+static_cast<int>(std::lround(clamp_axis(a,pan)));
}
inline Point clamp_pan(int vw,int vh,unsigned w,unsigned h,double z,Point pan){
    return {clamp_axis(axis(vw,w,z),pan.x),clamp_axis(axis(vh,h,z),pan.y)};
}
inline Rect draw_rect(int vw,int vh,unsigned w,unsigned h,double z,Point pan){
    const auto x=axis(vw,w,z),y=axis(vh,h,z);
    const int left=origin(x,pan.x),top=origin(y,pan.y);
    return {left,top,left+x.extent,top+y.extent};
}
inline Point choose_anchor(int vw,int vh,Rect photo,std::optional<Point> cursor={}){
    const int left=std::max(0,photo.left),top=std::max(0,photo.top);
    const int right=std::min(vw,photo.right),bottom=std::min(vh,photo.bottom);
    if(right<=left||bottom<=top)return {vw/2.0,vh/2.0};
    if(cursor&&cursor->x>=left&&cursor->x<right&&cursor->y>=top&&cursor->y<bottom)return *cursor;
    return {(left+right)/2.0,(top+bottom)/2.0};
}
inline double anchored_axis(const Axis& oldAxis,const Axis& newAxis,double pan,double anchor){
    if(oldAxis.extent==newAxis.extent&&oldAxis.base==newAxis.base)return clamp_axis(newAxis,pan);
    // Same normalized image coordinate under the anchor. Use the exact
    // integer raster extents but retain subpixel origin between operations.
    const double oldOrigin=oldAxis.base+clamp_axis(oldAxis,pan);
    const double nextOrigin=anchor-(anchor-oldOrigin)*double(newAxis.extent)/oldAxis.extent;
    return clamp_axis(newAxis,nextOrigin-newAxis.base);
}
inline Point anchored_pan(int vw,int vh,unsigned w,unsigned h,double oldZ,double newZ,Point oldPan,std::optional<Point> cursor={}){
    const auto anchor=choose_anchor(vw,vh,draw_rect(vw,vh,w,h,oldZ,oldPan),cursor);
    return {anchored_axis(axis(vw,w,oldZ),axis(vw,w,newZ),oldPan.x,anchor.x),
            anchored_axis(axis(vh,h,oldZ),axis(vh,h,newZ),oldPan.y,anchor.y)};
}
}
