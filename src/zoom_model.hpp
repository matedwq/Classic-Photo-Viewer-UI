#pragma once
#include <algorithm>
#include <cmath>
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
    return std::clamp(z*factor,fit_bound(fit),maximum);
}
}
