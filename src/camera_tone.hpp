#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace cpv::camera_tone {
// A global display correction only. No geometry or spatial frequencies
// from the camera reference can enter the rendered sensor image.
struct Response {
    static constexpr unsigned steps=16;
    std::array<double,steps+1> sum{},weight{},delta{};
    void observe(double x,double y){
        if(!(x>0&&x<255&&y>=0&&y<=255))return;
        const double u=x*(steps/255.);
        const auto i=unsigned(u);
        const double e=y-x;
        // Limit the influence of edges, registration errors and clips.
        const double confidence=12/std::max(12.,std::abs(e));
        for(unsigned j=i;j<=i+1;++j){
            const double w=confidence*(1-std::abs(u-j));
            sum[j]+=w*e;weight[j]+=w;
        }
    }
    void finish(){
        // Both endpoints are fixed. A minimum slope of 1/2 preserves
        // ordering even with little support in a highlight bin.
        constexpr double limit=255./(steps*2);
        for(unsigned i=1;i<steps;++i){
            const double d=(sum[i-1]+2*sum[i]+sum[i+1])/
                (24+weight[i-1]+2*weight[i]+weight[i+1]);
            delta[i]=std::clamp(d,std::max(-12.,delta[i-1]-limit),
                                std::min(12.,limit*(steps-i)));
        }
    }
    double operator()(double x) const{
        const double u=x*(steps/255.);
        const auto i=std::min(unsigned(u),steps-1);
        return x+std::lerp(delta[i],delta[i+1],u-i);
    }
};
using Curves=std::array<Response,3>;

// visit(validation, fn) supplies fitted RGB and camera RGB in display
// codes, using disjoint patches for the two passes. Reject weak evidence,
// large residuals and any correction that makes a channel worse.
template<class Visit> bool refine(Curves& curves,Visit visit){
    visit(false,[&](unsigned k,double x,double y){curves[k].observe(x,y);});
    for(auto& c:curves)c.finish();
    std::array<double,3> base{},trial{};
    unsigned count=0;
    visit(true,[&](unsigned k,double x,double y){
        base[k]+=std::abs(x-y);
        trial[k]+=std::abs(curves[k](x)-y);
        ++count;
    });
    double before=0,after=0;
    for(unsigned k=0;k<3;++k){
        if(trial[k]>base[k])return false;
        before+=base[k];after+=trial[k];
    }
    return count>=90&&before<=count*30.&&after+.15*count<before&&after<.98*before;
}
}
