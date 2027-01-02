#include "camera_tone.hpp"
#include <memory>
#include "raw.hpp"
#include "raw_bayer.hpp"
#include "raw_parallel.hpp"
#include <cstddef>
#include <algorithm>
#include <cmath>
#include <optional>
#include <stdexcept>

namespace cpv::raw {
namespace {
void verify(bool ok){if(!ok)throw std::runtime_error("Invalid RAW calibration");}
Triple apply3(const Matrix& a,const Triple& b){
    Triple v{};
    for(unsigned r=0;r<3;++r)for(unsigned k=0;k<3;++k)v[r]+=a[3*r+k]*b[k];
    return v;
}
Matrix mul(const Matrix& a,const Matrix& b){
    Matrix out{};
    for(unsigned i=0;i<3;++i)for(unsigned j=0;j<3;++j)
        for(unsigned k=0;k<3;++k)out[i*3+j]+=a[3*i+k]*b[k*3+j];
    return out;
}
Matrix inverse(const Matrix& a){
    Matrix b{};
    for(unsigned i=0;i<3;++i)for(unsigned j=0;j<3;++j){
        unsigned r=(i+1)%3,s=(i+2)%3,c=(j+1)%3,d=(j+2)%3;
        b[3*j+i]=a[3*r+c]*a[3*s+d]-a[3*r+d]*a[3*s+c];
    }
    double det=a[0]*b[0]+a[1]*b[3]+a[2]*b[6];
    verify(std::abs(det)>1e-12);
    for(double& x:b)x/=det;
    return b;
}
Matrix diagonal(const Triple& a){return {a[0],0,0,0,a[1],0,0,0,a[2]};}
Matrix interpolate(const Matrix& a,const Matrix& b,double t){
    Matrix m{};
    for(unsigned i=0;i<9;++i)m[i]=a[i]+t*(b[i]-a[i]);
    return m;
}
double illuminant_fraction(const Camera& c,const Triple& white){
    const double a=c.illuminant[0],b=c.illuminant[1];
    if(!a||!b||a==b)return 0;
    const double sum=white[0]+white[1]+white[2],denom=.1858*sum-white[1];
    if(std::abs(denom)<1e-9)return 0;
    const double v=(white[0]-.332*sum)/denom;
    const double temp=std::clamp(((449*v+3525)*v+6823.3)*v+5520.33,1800.,20000.);
    return std::clamp((1/temp-1/a)/(1/b-1/a),0.,1.);
}
}
void set_white_xy(Camera& c,double x,double y){
    // DNG AsShotWhiteXY is a scene white in CIE xy, before analog
    // balance and individual camera calibration. Work at that illuminant.
    verify(x>0&&y>0&&x+y<1);
    const Triple white{x/y,1,(1-x-y)/y};
    const double t=illuminant_fraction(c,white);
    auto n=apply3(interpolate(c.color[0],c.color[1],t),white);
    n=apply3(interpolate(c.calibration[0],c.calibration[1],t),n);
    for(unsigned k=0;k<3;++k)n[k]*=c.analog[k];
    const double maximum=*std::max_element(n.begin(),n.end());
    for(auto& v:n){v/=maximum;verify(v>1e-6&&v<=1);}
    c.neutral=n;
}
namespace {
// Map camera neutral to the display white using Bradford chromatic adaptation.
// Estimate the illuminant in chromaticity space, then interpolate dual
// calibrations in reciprocal temperature. This is a display rendering.
Matrix display(const Camera& c){
    constexpr Triple d65{0.95047,1,1.08883};
    constexpr Matrix bradford{.8951,.2664,-.1614,-.7502,1.7135,.0367,.0389,-.0685,1.0296};
    constexpr Matrix rgb{3.2404542,-1.5371385,-.4985314,-.969266,1.8760108,.041556,.0556434,-.2040259,1.0572252};
    auto n=c.neutral;
    Matrix result=identity;
    if(c.matrix){
        Matrix inv{},individual{};
        Triple white{};
        double fraction=0;
        double t=0;
        for(unsigned pass=0;pass<6;++pass){
            fraction=t;
            auto calibration=interpolate(c.calibration[0],c.calibration[1],t);
            auto colour=interpolate(c.color[0],c.color[1],t);
            auto m=mul(diagonal(c.analog),mul(calibration,colour));
            if(c.has_forward)individual=mul(diagonal(c.analog),calibration);
            inv=inverse(m);
            if(!c.neutral[0])n=apply3(m,d65);
            white=apply3(inv,n);
            const double next=illuminant_fraction(c,white);
            if(next==t)break;
            t=next;
        }
        if(c.has_forward){
            const auto reference=inverse(individual);
            auto balance=apply3(reference,n);
            if(std::all_of(balance.begin(),balance.end(),[](double x){return x>1e-6;})){
                for(auto& x:balance)x=1/x;
                const auto fm=interpolate(c.forward[0],c.forward[1],fraction);
                inv=mul(fm,mul(diagonal(balance),reference));
                white={.9642,1,.8249};
            }
        }
        auto src=apply3(bradford,white),dst=apply3(bradford,d65);
        for(unsigned i=0;i<3;++i){verify(src[i]>0);dst[i]/=src[i];}
        result=mul(rgb,mul(inverse(bradford),mul(diagonal(dst),mul(bradford,inv))));
    }else if(n[0]){
        for(unsigned i=0;i<3;++i)result[4*i]=1/n[i];
    }else n={1,1,1};
    double scale=*std::max_element(n.begin(),n.end())*std::exp2(c.exposure);
    for(auto& x:result){x*=scale;verify(std::abs(x)<1e6);}
    return result;
}
// Clip recovery is restricted to one saturated channel with two agreeing
// witnesses. Fade smoothly as either witness reaches the sensor ceiling.
struct HighlightRecovery {
    const Triple& neutral;
    bool enabled;
    explicit HighlightRecovery(const Sensor& s):neutral(s.camera.neutral),
        enabled(s.bayer&&s.camera.matrix&&!s.spatial()&&!s.inverse_radius2&&
                !s.warp&&!s.rgb_gain.width&&s.curves[0].empty()&&
                std::all_of(neutral.begin(),neutral.end(),[](double n){return n>=.05&&n<=8;})){}
    template<class T> void operator()(std::array<T,3>& v)const{
        if(!enabled||std::max({v[0],v[1],v[2]})<1)return;
        const unsigned c=v[0]>=1?0:v[1]>=1?1:2,l=(c+1)%3,r=(c+2)%3;
        const double peak=std::max(v[l],v[r]);
        if(peak>=1)return;
        const double a=v[l]/neutral[l],b=v[r]/neutral[r];
        const double estimate=.5*(a+b)*neutral[c];
        if(estimate<=v[c])return;
        const double weight=std::max(0.,1-25*std::abs(a-b)/(a+b))*std::min(1.,(1-peak)*50);
        v[c]=T(v[c]+weight*std::min(estimate-v[c],.25));
    }
};
using Transfer = std::array<std::uint8_t,16385>;
const Transfer& standard_curve(){
    static const auto lut=[]{
        std::array<std::uint8_t,16385> a{};
        for(unsigned i=0;i<a.size();++i){
            double x=i/16384.;
            a[i]=static_cast<std::uint8_t>(255*(x<=.0031308?12.92*x:1.055*std::pow(x,1/2.4)-.055)+.5);
        }
        return a;
    }();
    return lut;
}
std::uint8_t srgb(float value,const Transfer& lut=standard_curve()){
    return lut[unsigned(std::clamp(value,0.f,1.f)*16384+.5f)];
}
using Pixel=std::array<float,3>;
// ProfileGainTableMap and ProfileGainTableMap2, DNG 1.7.1. Fold the
// camera/Bradford transform into linear RIMM once. Spatial interpolation
// and level interpolation commute, so each pixel reads just eight entries.
struct ProfileRender {
    const Sensor::Profile& p;
    struct Tap {unsigned a,b;float t;};
    std::vector<Tap> horizontal,vertical;
    std::array<float,9> input{},output{};
    std::unique_ptr<Transfer> fallback;
    void meter(const Sensor& s,unsigned w,unsigned h);
    ProfileRender(const Sensor& s,const Matrix& camera,unsigned w,unsigned h):p(s.profile){
        if(!p.width)return;
        constexpr Matrix rimmXYZ{.7976749,.1351917,.0313534,.2880402,.7118741,.0000857,0,0,.82521};
        // Linear sRGB to D50 PCS, including chromatic adaptation.
        constexpr Matrix srgbXYZ{.4360747,.3850649,.1430804,.2225045,.7168786,.0606169,.0139322,.0971045,.7141733};
        auto convert=mul(inverse(rimmXYZ),srgbXYZ);
        auto forward=mul(convert,camera),back=inverse(convert);
        for(unsigned i=0;i<9;++i){input[i]=float(forward[i]);output[i]=float(back[i]);}
        auto taps=[](unsigned count,unsigned extent,unsigned offset,unsigned active,
                     double origin,double spacing,unsigned n,unsigned step){
            std::vector<Tap> result(count);
            for(unsigned i=0;i<count;++i){
                double xy=((i+.5)*extent/count+offset)/active;
                double index=std::clamp((xy-origin)/spacing,0.,double(n-1));
                unsigned a=unsigned(index);
                result[i]={a*step,std::min(a+1,n-1)*step,float(index-a)};
            }
            return result;
        };
        horizontal=taps(w,s.w,s.x-s.left,s.right-s.left,p.x0,p.dx,p.width,p.levels);
        vertical=taps(h,s.h,s.y-s.top,s.bottom-s.top,p.y0,p.dy,p.height,p.width*p.levels);
        if(p.tone.empty()&&s.camera.matrix&&s.camera.exposure>0)meter(s,w,h);
    }
    Pixel linear(unsigned x,unsigned y,const Pixel& v)const{
        auto product=[](const auto& m,const Pixel& a,unsigned k){
            return m[k]*a[0]+m[k+1]*a[1]+m[k+2]*a[2];
        };
        Pixel r{product(input,v,0),product(input,v,3),product(input,v,6)};
        const auto& w=p.weights;
        auto [lo,hi]=std::minmax({r[0],r[1],r[2]});
        float z=std::clamp(product(w,r,0)+lo*w[3]+hi*w[4],0.f,1.f);
        if(p.gamma!=1)z=std::pow(z,p.gamma);
        z=std::min(z*p.levels,float(p.levels-1));
        unsigned a=unsigned(z),b=std::min(a+1,p.levels-1);
        auto mix=[](float l,float h,float t){return l+t*(h-l);};
        auto at=[&](unsigned offset){return mix(p.gains[offset+a],p.gains[offset+b],z-a);};
        auto u=horizontal[x],t=vertical[y];
        auto row=[&](unsigned j){return mix(at(j+u.a),at(j+u.b),u.t);};
        float gain=mix(row(t.a),row(t.b),t.t);
        for(auto& channel:r){
            channel*=gain;
            if(!p.tone.empty()){
                float pos=std::clamp(channel,0.f,1.f)*16384;
                unsigned i=std::min(16383u,unsigned(pos));
                channel=mix(p.tone[i],p.tone[i+1],pos-i);
            }
        }
        return {product(output,r,0),product(output,r,3),product(output,r,6)};
    }
    // Integer linear DNGs have at most 65536 input codes per plane.
    // Work on consecutive columns while the two gain rows are in cache.
    // Keep the scalar order of both trilinear and curve interpolation.
    template<bool tone> void scan(const std::uint16_t* source,const std::vector<float>* channels,
                                  unsigned y,unsigned width,std::uint8_t* dst,std::ptrdiff_t step)const{
        auto [ta,tb,t]=vertical[y];
        auto top=p.gains.data()+ta;
        auto bottom=p.gains.data()+tb;
        const auto& transfer=fallback?*fallback:standard_curve();
        const auto& w=p.weights;
        auto mix=[](float l,float h,float f){return l+f*(h-l);};
        const float maxIndex=float(p.levels-1);
        constexpr unsigned n=32;
        unsigned x=0;
        for(;x+n<=width;x+=n){
            alignas(64) float r[n],g[n],b[n],z[n],gain[n];
            for(unsigned k=0;k<n;++k){
                const auto* q=source+3*(x+k);
                r[k]=channels[0][q[0]];g[k]=channels[1][q[1]];b[k]=channels[2][q[2]];
            }
            for(unsigned k=0;k<n;++k){
                float cr=r[k],cg=g[k],cb=b[k];
                r[k]=input[0]*cr+input[1]*cg+input[2]*cb;
                g[k]=input[3]*cr+input[4]*cg+input[5]*cb;
                b[k]=input[6]*cr+input[7]*cg+input[8]*cb;
                float hi=std::max(std::max(r[k],g[k]),b[k]);
                float v=w[0]*r[k]+w[1]*g[k]+w[2]*b[k]+hi*w[4];
                z[k]=std::min(std::clamp(v,0.f,1.f)*p.levels,maxIndex);
            }
            for(unsigned k=0;k<n;++k){
                auto u=horizontal[x+k];
                unsigned a=unsigned(z[k]),next=std::min(a+1,p.levels-1);
                auto at=[&](const float* q){return mix(q[a],q[next],z[k]-a);};
                auto row=[&](const float* q){return mix(at(q+u.a),at(q+u.b),u.t);};
                gain[k]=mix(row(top),row(bottom),t);
            }
            auto apply=[&](float* plane){
                for(unsigned k=0;k<n;++k){
                    float v=plane[k]*gain[k];
                    if constexpr(tone){
                        float pos=std::clamp(v,0.f,1.f)*16384;
                        auto a=std::min(16383u,unsigned(pos));
                        v=mix(p.tone[a],p.tone[a+1],pos-a);
                    }
                    plane[k]=v;
                }
            };
            apply(r);apply(g);apply(b);
            for(unsigned k=0;k<n;++k){
                float a=r[k],c=g[k],d=b[k];
                r[k]=output[0]*a+output[1]*c+output[2]*d;
                g[k]=output[3]*a+output[4]*c+output[5]*d;
                b[k]=output[6]*a+output[7]*c+output[8]*d;
            }
            for(unsigned k=0;k<n;++k){
                auto q=dst+step*(x+k);
                q[0]=srgb(b[k],transfer);q[1]=srgb(g[k],transfer);q[2]=srgb(r[k],transfer);q[3]=255;
            }
        }
        for(;x<width;++x){
            auto q=source+x*3;
            write(dst+step*x,x,y,{channels[0][q[0]],channels[1][q[1]],channels[2][q[2]]});
        }
    }
    void write(std::uint8_t* dst,unsigned x,unsigned y,const Pixel& v)const{
        const auto rgb=linear(x,y,v);
        const auto& transfer=fallback?*fallback:standard_curve();
        for(unsigned i=0;i<3;++i)dst[2-i]=srgb(rgb[i],transfer);
        dst[3]=255;
    }
};
// Super CCD samples occupy alternate locations of a diagonal lattice.
// Reconstruct on the native square pitch before applying the color matrix.
struct Diamond {
    struct Tap{int dx,dy;unsigned channel;float weight;};
    struct Kernel{std::array<Tap,25> taps{};unsigned count{};};
    std::array<Kernel,64> kernels{};
    const Sensor& s;
    explicit Diamond(const Sensor& sensor):s(sensor){
        for(int y=0;y<8;++y)for(int x=0;x<8;++x){
            auto& k=kernels[y*8+x];
            for(int j=-3;j<=3;++j)for(int i=-3;i<=3;++i){
                int u=x+8+i,v=y+8+j;
                if((u^v)&1)continue;
                if(s.double_width)u/=2;else v/=2;
                auto c=s.diamond[(v%4)*4+u%4];
                k.taps[k.count++]={i,j,c,1.f/float(std::max(1,i*i+j*j))};
            }
        }
    }
    Pixel sample(unsigned x,unsigned y)const{
        auto& k=kernels[(y%8)*8+x%8];
        Pixel values{},weights{};
        unsigned exact=3;
        auto data=s.samples.data()+s.y*s.width+s.x;
        for(unsigned i=0;i<k.count;++i){
            auto& tap=k.taps[i];
            unsigned u=x+tap.dx,v=y+tap.dy;
            if(u>=s.w||v>=s.h)continue;
            if(s.double_width)u/=2;else v/=2;
            unsigned c=tap.channel;
            float value=float(data[v*s.width+u]);
            if(!tap.dx&&!tap.dy){
                exact=c;values[c]=value;weights[c]=1;
            }else if(c!=exact){
                values[c]+=value*tap.weight;
                weights[c]+=tap.weight;
            }
        }
        for(unsigned i=0;i<3;++i){
            verify(weights[i]>0&&s.white[i]>s.black[0]);
            values[i]=float(std::clamp((values[i]/weights[i]-s.black[0])/(s.white[i]-s.black[0]),0.,1.));
        }
        return values;
    }
};
struct Lines {
    const Sensor& s;
    std::vector<float> ring;
    std::span<const float> levels;
    std::span<const float> phases;
    explicit Lines(const Sensor& sensor):s(sensor),ring(std::size_t(s.width)*(s.xtrans?5:s.half_pitch_x?4:3)){if(s.xtrans)init6();}
    float level(unsigned x,unsigned y,unsigned c)const{
        unsigned ax=x-s.left,ay=y-s.top;
        double black=s.black[((ay%s.black_h)*s.black_w+ax%s.black_w)*s.channels+c];
        if(!s.delta_h.empty())black+=s.delta_h[ax];
        if(!s.delta_v.empty())black+=s.delta_v[ay];
        verify(black<s.white[c]);
        const auto index=(std::size_t(y)*s.width+x)*s.channels+c;
        const double raw=s.floating.empty()?double(s.samples[index]):double(s.floating[index]);
        float v=float(std::clamp((raw-black)/(s.white[c]-black),0.,1.));
        if(s.emerald_gain!=1 && !(ax%2 || ay%2))v=float(v*s.emerald_gain);
        const unsigned phase=s.has_gains&&!s.shared_gain?(ay%2)*2+ax%2:c;
        auto apply=[&](unsigned begin,unsigned end){
            for(unsigned i=begin;i<end;++i){
                const auto& op=s.axis[i];
                if(c<op.plane||c-op.plane>=op.planes||ax<op.left||ax>=op.right||
                   ay<op.top||ay>=op.bottom)continue;
                const unsigned x0=ax-op.left,y0=ay-op.top;
                if(y0%op.rows||x0%op.cols)continue;
                if(op.lookup){
                    const auto index=unsigned(std::clamp(v,0.f,1.f)*65535+.5f);
                    v=op.values[std::min(index,unsigned(op.values.size()-1))];
                    continue;
                }
                const float d=op.values[op.column?x0/op.cols:y0/op.rows];
                v=std::clamp(op.scale?v*d:v+d,0.f,1.f);
            }
        };
        if(!s.axis.empty())apply(0,s.correction_split[phase]);
        if(s.has_gains){
            const auto& map=s.gain_maps[phase];
            if(!map.gains.empty()&&(!s.shared_gain||
               (ax>=map.left&&ax<map.right&&ay>=map.top&&ay<map.bottom))){
                double u=std::clamp((ax+.5)*map.scale_x-map.origin_x,0.,double(map.width-1));
                double vpos=std::clamp((ay+.5)*map.scale_y-map.origin_y,0.,double(map.height-1));
                unsigned i=unsigned(u),j=unsigned(vpos);
                auto row=[&](unsigned r){
                    auto p=map.gains.data()+r*map.width;
                    return p[i]+(p[std::min(i+1,map.width-1)]-p[i])*(u-i);
                };
                double a=row(j),b=row(std::min(j+1,map.height-1));
                v=static_cast<float>(std::min(1.,v*(a+(b-a)*(vpos-j))));
            }
        }
        if(!s.curves[c].empty())v=s.curves[c][unsigned(v*65535+.5f)];
        if(!s.axis.empty())apply(s.correction_split[phase],unsigned(s.axis.size()));
        return v;
    }
    float* line(unsigned y){return ring.data()+(y%(s.xtrans?5:s.half_pitch_x?4:3))*s.width;}
    void load(unsigned y){
        auto p=line(y);
        if(!s.floating.empty()){
            for(unsigned x=s.left;x<s.right;++x)p[x]=level(x,y,0);
            return;
        }
        if(!levels.empty()){
            const auto input=s.samples.data()+std::size_t(y)*s.width;
            for(unsigned x=s.left;x<s.right;++x)p[x]=levels[input[x]];
            return;
        }
        if(!phases.empty()){
            const auto input=s.samples.data()+std::size_t(y)*s.width;
            const auto base=phases.data()+((y-s.top)&1)*131072;
            for(unsigned x=s.left;x<s.right;++x)p[x]=base[65536*((x-s.left)&1)+input[x]];
            return;
        }
        if (s.emerald_gain != 1 && s.channels == 1 && s.black_w == 2 && s.black_h == 2 &&
            s.black.size() == 4 && !s.spatial() && s.delta_h.empty() && s.delta_v.empty() && s.curves[0].empty()) {
            // Sony RGBE uses two alternating black levels in each row.
            // Retain the float rounding before applying the emerald gain.
            const unsigned phase = (y - s.top) % 2;
            const double a = s.black[2 * phase], b = s.black[2 * phase + 1];
            const double ar = s.white[0] - a, br = s.white[0] - b;
            verify(ar > 0 && br > 0);
            const auto input = s.samples.data() + std::size_t(y) * s.width;
            for (unsigned x = s.left; x < s.right; x += 2)
                p[x] = float(std::clamp((input[x] - a) / ar, 0., 1.));
            for (unsigned x = s.left + 1; x < s.right; x += 2)
                p[x] = float(std::clamp((input[x] - b) / br, 0., 1.));
            if (!phase)
                for (unsigned x = s.left; x < s.right; x += 2)
                    p[x] = float(p[x] * s.emerald_gain);
        } else if(!s.spatial()&&s.black.size()==1&&s.delta_h.empty()&&s.delta_v.empty()&&s.curves[0].empty()){
            const double black=s.black[0],range=s.white[0]-black;
            verify(range>0);
            auto input=s.samples.data()+std::size_t(y)*s.width;
            for(unsigned x=s.left;x<s.right;++x)p[x]=float(std::clamp((input[x]-black)/range,0.,1.));
        }else for(unsigned x=s.left;x<s.right;++x)p[x]=level(x,y,0);
    }
    struct Tap{int dx,dy;unsigned channel;float weight;};
    struct Kernel{std::array<Tap,24> taps{};unsigned count{};};
    std::array<Kernel,36> kernels{};
    // Interior X-Trans pixels repeat every six columns. Map their taps to
    // the five-row ring once, preserving the accumulation order per channel.
    struct Interior {
        struct Entry { int delta; float weight; int dx,dy; };
        std::array<Entry,24> taps{};
        struct Axis {
            int lo{},hi{};
            float leftWeight{},inverseDistance{};
            float estimate(const float* base,float& gradient) const {
                const float a=base[lo],b=base[hi];
                gradient=std::abs(a-b)*inverseDistance;
                return b+(a-b)*leftWeight;
            }
        };
        Axis horizontal{},vertical{};
        // Nearest measured green on the two adjacent columns and rows.
        // All offsets address the same five-row buffer as the colour taps.
        std::array<int,4> guide{};
        unsigned count[3]{};
        Pixel denominator{};
    };
    std::vector<Interior> interior;
    void init6(){
        interior.resize(36*5);
        // Precompute the local interpolation stencil once for each of
        // the 36 X-Trans phases. Preserve the measured channel exactly.
        for(int y=0;y<6;++y)for(int x=0;x<6;++x){
            auto phase=y*6+x;
            auto& kernel=kernels[phase];
            for(int j=-2;j<=2;++j)for(int i=-2;i<=2;++i){
                auto c=s.mosaic6[((y+j+6)%6)*6+(x+i+6)%6];
                if(c==s.mosaic6[phase])continue;
                kernel.taps[kernel.count++]={i,j,c,1.f/float(i*i+j*j)};
            }
            for(int row=0;row<5;++row){
                auto& fast=interior[row*36+phase];
                // A red/blue photosite can have asymmetric green brackets
                // (one step on one side, two on the other). Find both
                // brackets once per phase, including ring wrap.
                if(s.mosaic6[phase]!=1){
                    auto bracket=[&](int dx,int dy,Interior::Axis& axis){
                        auto green=[&](int i){return s.mosaic6[((y+dy*i+6)%6)*6+(x+dx*i+6)%6]==1;};
                        int l=green(-1)?1:2,r=green(1)?1:2;
                        if(!green(-l)||!green(r))return;
                        auto delta=[&](int i){return ((row+5+dy*i)%5)*int(s.width)+dx*i;};
                        axis={delta(-l),delta(r),float(r)/float(l+r),1.f/float(l+r)};
                    };
                    bracket(1,0,fast.horizontal);bracket(0,1,fast.vertical);
                }
                for(int a=0;a<4;++a){
                    const int side=(a&1)?1:-1;
                    for(int t:{0,-1,1,-2,2}){
                        const int dx=a<2?side:t,dy=a<2?t:side;
                        if(s.mosaic6[((y+dy+6)%6)*6+(x+dx+6)%6]!=1)continue;
                        fast.guide[a]=((row+5+dy)%5)*int(s.width)+dx;
                        break;
                    }
                }
                unsigned next=0;
                for(unsigned c=0;c<3;++c){
                    for(unsigned i=0;i<kernel.count;++i){
                        const auto& t=kernel.taps[i];
                        if(t.channel!=c)continue;
                        fast.taps[next++]={((row+5+t.dy)%5)*int(s.width)+t.dx,t.weight,t.dx,t.dy};
                        fast.denominator[c]+=t.weight;
                    }
                    fast.count[c]=next;
                    verify(c==s.mosaic6[phase]||fast.denominator[c]>0);
                }
            }
        }
    }
    Pixel fuji(unsigned x,unsigned y){
        unsigned phase=((y-s.top)%6)*6+(x-s.left)%6;
        const auto& kernel=kernels[phase];
        Pixel v{},weights{};
        auto measured=s.mosaic6[phase];
        v[measured]=line(y)[x];weights[measured]=1;
        if(x>=s.left+2&&x+2<s.right&&y>=s.top+2&&y+2<s.bottom){
            const auto& k=interior[(y%5)*36+phase];
            auto base=ring.data()+x;
            auto sum=[&](unsigned c){
                unsigned i=c?k.count[c-1]:0,end=k.count[c];
                float result=0;
                // Ordinary X-Trans filters use exactly 4, 5, 6 or 14
                // samples. Keep the accumulation order, including on
                // uncommon CFA layouts which take the counted loop.
                auto add=[&](){const auto& t=k.taps[i++];result+=t.weight*base[t.delta];};
                switch(end-i){
                case 14: add();add();add();add();add();add();add();add(); [[fallthrough]];
                case 6: add(); [[fallthrough]];
                case 5: add(); [[fallthrough]];
                case 4: add();add();add();add();break;
                default: while(i<end)add();break;
                }
                return result/k.denominator[c];
            };
            if(measured!=1){
                // Use a linear estimate along a clear edge. Weak texture,
                // ties and unusual mosaics keep the full 5x5 estimate.
                if(k.horizontal.inverseDistance&&k.vertical.inverseDistance){
                    float h,g;
                    const auto across=k.horizontal.estimate(base,h),along=k.vertical.estimate(base,g);
                    if(h+g<.003f&&std::abs(across-along)<.003f)v[1]=.5f*(across+along);
                    else if(h*3+.015f<g)v[1]=across;
                    else if(g*3+.015f<h)v[1]=along;
                    else v[1]=sum(1);
                }else v[1]=sum(1);
            }
            if(measured!=0)v[0]=sum(0);
            if(measured!=2)v[2]=sum(2);
            // On a well-resolved step, exclude samples from the far side
            // only if chroma follows the measured green edge. No sharpening
            // of fine textures, saturated colour transitions or flat fields.
            const float l=base[k.guide[0]],r=base[k.guide[1]];
            const float u=base[k.guide[2]],d=base[k.guide[3]];
            float h=std::abs(l-r),g=std::abs(u-d);
            if(std::max(h,g)>.06f+3*std::min(h,g)){
                const bool horizontal=h>g;
                const float a=horizontal?l:u,b=horizontal?r:d;
                const float da=std::abs(a-v[1]),db=std::abs(b-v[1]);
                if(4*std::min(da,db)<std::max(da,db)){
                    const int side=da<db?-1:1;
                    const float weight=1-4*std::min(da,db)/std::max(da,db);
                    auto refine=[&](unsigned c){
                        float acc=0,w=0;
                        for(unsigned i=c?k.count[c-1]:0;i<k.count[c];++i){
                            const auto& t=k.taps[i];
                            if((horizontal?t.dx:t.dy)*side<0)continue;
                            acc+=t.weight*base[t.delta];w+=t.weight;
                        }
                        if(w>0){
                            const float diff=acc/w-v[c];
                            if(diff*side*(b-a)>0)v[c]+=diff*weight;
                        }
                    };
                    if(measured!=0)refine(0);
                    if(measured!=2)refine(2);
                }
            }
            return v;
        }
        for(unsigned i=0;i<kernel.count;++i){
            const auto& tap=kernel.taps[i];
            unsigned u=x+tap.dx,t=y+tap.dy;
            if(u<s.left||u>=s.right||t<s.top||t>=s.bottom)continue;
            v[tap.channel]+=tap.weight*line(t)[u];
            weights[tap.channel]+=tap.weight;
        }
        for(unsigned k=0;k<3;++k){
            verify(weights[k]>0);
            v[k]/=weights[k];
        }
        return v;
    }
    // Interpolate within the measured endpoints, using local green as
    // the edge coordinate. Do not infer chroma from green alone.
    static float guided(float a,float b,float ga,float gb,float center,float fallback){
        float delta=gb-ga;
        if(std::abs(delta)<.02f||(b-a)*delta<=0)return fallback;
        return a+(b-a)*std::clamp((center-ga)/delta,0.f,1.f);
    }
    template<int color=-1,int across=-1>
    Pixel bayer(unsigned x,unsigned y,const float* a,const float* b,const float* d){
        // Reflect borders without changing CFA phase. Interpolate in linear light.
        unsigned l=x==s.left?x+1:x-1,r=x+1==s.right?x-1:x+1;
        unsigned phase=((y-s.top)%2)*2+(x-s.left)%2;
        unsigned c=color<0?s.pattern[phase]:unsigned(color);
        Pixel v{};v[c]=b[x];
        if(c==1){
            if(s.emerald_gain!=1){
                // Reconstruct both green responses at the same location.
                // Without this step the distinct RGBE sensitivities form
                // a visible checkerboard even in a uniform color patch.
                v[1]=.5f*b[x]+.125f*(a[l]+a[r]+d[l]+d[r]);
            }
            auto h=across<0?s.pattern[phase^1]:unsigned(across);
            v[h]=(b[l]+b[r])*.5f;v[2-h]=(a[x]+d[x])*.5f;
            if(s.directional&&s.emerald_gain==1&&l!=r&&a!=d){
                if(std::abs(b[l]-b[r])>.01f&&std::abs(a[l]-d[l])+std::abs(a[r]-d[r])<std::abs(a[l]-a[r]))
                    v[h]=guided(b[l],b[r],.5f*(a[l]+d[l]),.5f*(a[r]+d[r]),v[1],v[h]);
                if(std::abs(a[x]-d[x])>.01f&&std::abs(a[l]-a[r])+std::abs(d[l]-d[r])<std::abs(a[l]-d[l]))
                    v[2-h]=guided(a[x],d[x],.5f*(a[l]+a[r]),.5f*(d[l]+d[r]),v[1],v[2-h]);
            }
        }else{
            v[1]=(b[l]+b[r]+a[x]+d[x])*.25f;
            v[2-c]=(a[l]+a[r]+d[l]+d[r])*.25f;
            if(s.directional){
                // Compare differences within one color. Keep the isotropic
                // estimate in noise and at ties, so flat fields stay flat.
                auto pair=[](float l0,float l1,float r0,float r1,float average){
                    const float h=std::abs(l0-l1),v=std::abs(r0-r1);
                    if(h*2+.002f<v)return (l0+l1)*.5f;
                    if(v*2+.002f<h)return (r0+r1)*.5f;
                    return average;
                };
                // A reflected neighbour makes one gradient identically
                // zero at a border. A real pair along the edge has two
                // independent samples, even when the scene is textured.
                if(s.balance_edges&&((l==r)!=(a==d)))
                    v[1]=l==r?(a[x]+d[x])*.5f:(b[l]+b[r])*.5f;
                else v[1]=pair(b[l],b[r],a[x],d[x],v[1]);
                v[2-c]=pair(a[l],d[r],a[r],d[l],v[2-c]);
                if(s.emerald_gain==1&&l!=r&&a!=d){
                    const float xdiff=std::abs(b[l]-b[r]),ydiff=std::abs(a[x]-d[x]);
                    if(xdiff>3*ydiff+.02f)
                        v[2-c]=guided(.5f*(a[l]+d[l]),.5f*(a[r]+d[r]),b[l],b[r],v[1],v[2-c]);
                    else if(ydiff>3*xdiff+.02f)
                        v[2-c]=guided(.5f*(a[l]+a[r]),.5f*(d[l]+d[r]),a[x],d[x],v[1],v[2-c]);
                }
            }
        }
        return v;
    }
    Pixel mosaic(unsigned x,unsigned y){
        return bayer(x,y,line(y==s.top?y+1:y-1),line(y),line(y+1==s.bottom?y-1:y+1));
    }
};
}
namespace {
// Apply the DNG stage-three operations in camera space before sRGB encoding.
// The thumbnail path stores only its reduced linear raster.
void rgb_gain(const Sensor::GainMap& g,double x,double y,Pixel& v){
    if(g.right&&(x<g.left||y<g.top||x>=g.right||y>=g.bottom))return;
    if((g.rows>1&&(unsigned(y)-g.top)%g.rows)||(g.cols>1&&(unsigned(x)-g.left)%g.cols))return;
    double u=std::clamp(x*g.scale_x-g.origin_x,0.,double(g.width-1));
    double t=std::clamp(y*g.scale_y-g.origin_y,0.,double(g.height-1));
    unsigned i=unsigned(u),j=unsigned(t);
    auto gain=[&](unsigned c){
        auto at=[&](unsigned row){
            auto p=g.gains.data()+g.channels*row*g.width+c;
            return std::lerp(double(p[i*g.channels]),double(p[g.channels*std::min(i+1,g.width-1)]),u-i);
        };
        return std::lerp(at(j),at(std::min(j+1,g.height-1)),t-j);
    };
    const double shared=g.channels==1?gain(0):0;
    for(unsigned k=g.first;k<g.first+g.planes;++k)
        v[k]=float(std::clamp(v[k]*(g.channels==1?shared:gain(k)),0.,1.));
}
void correct_rgb(const Sensor& s,double x,double y,Pixel& v,bool after){
    const unsigned end=after||!s.warp?unsigned(s.colour.size()):s.warp_position;
    const unsigned col=unsigned(x),row=unsigned(y);
    for(unsigned i=after?s.warp_position:0;;++i){
        if(s.rgb_gain.width&&s.gain_after_warp==after&&i==s.gain_position)
            rgb_gain(s.rgb_gain,x,y,v);
        if(i==end)break;
        const auto& [a,coeff,gain,vignette]=s.colour[i];
        if(gain.width){rgb_gain(gain,x,y,v);continue;}
        if(vignette){
            const double dx=x+s.left-s.center_x,dy=y+s.top-s.center_y;
            const double r=(dx*dx+dy*dy)*s.inverse_radius2;
            double factor=0;
            for(unsigned k=5;k;--k)factor=r*(factor+s.radial[k-1]);
            for(auto& channel:v)channel=std::clamp(channel*float(1+factor),0.f,1.f);
            continue;
        }
        if(col<a.left||col>=a.right||row<a.top||row>=a.bottom)continue;
        const auto u=col-a.left,t=row-a.top;
        if(t%a.rows||u%a.cols)continue;
        for(unsigned c=a.plane;c<a.plane+a.planes;++c){
            if(a.lookup){
                unsigned code=unsigned(std::clamp(v[c],0.f,1.f)*65535+.5f);
                v[c]=a.values[std::min(code,unsigned(a.values.size()-1))];
            }else if(!coeff.empty()){
                double value=0;
                for(auto j=coeff.size();j;--j)value=value*v[c]+coeff[j-1];
                v[c]=float(std::clamp(value,0.,1.));
            }else{
                float d=a.values[a.column?u/a.cols:t/a.rows];
                v[c]=std::clamp(a.scale?v[c]*d:v[c]+d,0.f,1.f);
            }
        }
    }
}
// A linear camera profile can reserve highlight headroom and supply
// a gain map but no SDR tone curve. Estimate diffuse white from sparse
// sensor samples, never from the JPEG. Exclude isolated clipped highlights,
// flat fields and near-black samples. Apply one bounded monotone curve to
// all channels, preserving black and white and rolling off the highlights.
void ProfileRender::meter(const Sensor& s,unsigned w,unsigned h){
    if(s.channels!=3||s.bayer||s.warp||s.w<64||s.h<64||!w||!h)return;
    Lines lines(s);
    std::array<unsigned,1024> bins{};
    constexpr unsigned n=64;
    for(unsigned j=0;j<n;++j)for(unsigned i=0;i<n;++i){
        auto at=[](unsigned k,unsigned size){return unsigned((2*k+1)*std::uint64_t(size)/(2*n));};
        const unsigned x=s.x+at(i,s.w),y=s.y+at(j,s.h);
        Pixel a{lines.level(x,y,0),lines.level(x,y,1),lines.level(x,y,2)};
        if(s.rgb_gain.width||!s.colour.empty())
            correct_rgb(s,x-s.left+.5,y-s.top+.5,a,false);
        const auto v=linear(at(i,w),at(j,h),a);
        const float peak=std::max({v[0],v[1],v[2]});
        if(!std::isfinite(peak))return;
        ++bins[unsigned(std::clamp(peak,0.f,1.f)*1023+.5f)];
    }
    auto quantile=[&](unsigned target){
        unsigned count=0;
        for(unsigned i=0;i<bins.size();++i)if((count+=bins[i])>=target)return i;
        return 1023u;
    };
    // Put the 99th percentile near 75% linear white before compression.
    // Cap the lift at three stops. The rational shoulder joins the linear
    // segment with unit slope at the knee, mapping gain back to white.
    const unsigned white=quantile(n*n*99/100);
    if(white<32||white>=768||quantile(n*n/10)*2>=white)return;
    const double gain=std::min(8.,768./white);
    fallback=std::make_unique<Transfer>();
    constexpr double knee=.6;
    for(unsigned i=0;i<fallback->size();++i){
        const double u=gain*i/16384.;
        const double v=u<=knee?u:knee+(u-knee)/(1+(u-knee)*(1/(1-knee)-1/(gain-knee)));
        (*fallback)[i]=srgb(float(v));
    }
}
void rectify(const Sensor& s,std::vector<Pixel>& linear,unsigned w,unsigned h,Image& out){
    const double sx=double(s.w)/w,sy=double(s.h)/h;
    const double ox=s.x-s.left,oy=s.y-s.top,aw=s.right-s.left,ah=s.bottom-s.top;
    const double cx=aw*s.warp_x,cy=ah*s.warp_y;
    const double rx=std::max(cx,aw-cx),ry=std::max(cy,ah-cy);
    const double radius=std::sqrt(rx*rx+ry*ry);
    const auto matrix=display(s.camera);
    const ProfileRender profile(s,matrix,w,h);
    if((s.rgb_gain.width&&!s.gain_after_warp)||s.warp_position||(!s.warp&&!s.colour.empty())){
        rows(h,w,[&](unsigned start,unsigned end){
            for(unsigned y=start;y<end;++y)for(unsigned x=0;x<w;++x)
                correct_rgb(s,ox+(x+.5)*sx,oy+(y+.5)*sy,linear[std::size_t(y)*w+x],false);
        });
    }
    rows(h,w,[&](unsigned start,unsigned end){
        for(unsigned j=start;j<end;++j)for(unsigned i=0;i<w;++i){
            const double px=ox+(i+.5)*sx,py=oy+(j+.5)*sy;
            const double x=(px-cx)/radius,y=(py-cy)/radius,r=x*x+y*y;
            Pixel v=linear[std::size_t(j)*w+i];
            // WarpFisheye uses an odd polynomial in the angle of the
            // normalized radius. Evaluate the centre by its limiting scale.
            double r2=r,factor=1;
            if(s.fisheye&&r>0){
                const double length=std::sqrt(r),theta=std::atan(length);
                r2=theta*theta;factor=theta/length;
            }
            if(s.warp)for(unsigned c=0;c<3;++c){
                const auto& k=s.distortion[c];
                auto scale=factor*(k[0]+r2*(k[1]+r2*(k[2]+r2*k[3])));
                auto dx=x*scale+2*k[4]*x*y+k[5]*(r+2*x*x);
                auto dy=y*scale+2*k[5]*x*y+k[4]*(r+2*y*y);
                double u=std::clamp((cx+radius*dx-ox)/sx-.5,0.,double(w-1));
                double t=std::clamp((cy+radius*dy-oy)/sy-.5,0.,double(h-1));
                unsigned a=unsigned(u),b=unsigned(t);
                auto at=[&](unsigned row){
                    const auto p=linear.data()+std::size_t(row)*w;
                    const double left=p[a][c];
                    return left+(p[std::min(a+1,w-1)][c]-left)*(u-a);
                };
                const double top=at(b);
                v[c]=float(top+(at(std::min(b+1,h-1))-top)*(t-b));
            }
            if(s.warp&&(s.gain_after_warp||s.warp_position<s.colour.size()))correct_rgb(s,px,py,v,true);
            auto o=s.orientation;
            unsigned u=(o==2||o==3||o==7||o==8)?w-1-i:i,t=(o==3||o==4||o==6||o==7)?h-1-j:j;
            if(o>=5)std::swap(u,t);
            auto dst=out.pixels.data()+4*(std::size_t(t)*out.width+u);
            if(s.profile.width){profile.write(dst,i,j,v);continue;}
            for(unsigned c=0;c<3;++c)
                dst[2-c]=srgb(float(matrix[3*c]*v[0]+matrix[3*c+1]*v[1]+matrix[3*c+2]*v[2]));
            dst[3]=255;
        }
    });
}
}
// The reduced CRX track is an even RGGB raster. Combine complete
// quads in linear light before the display transform and final area resize.
// Integrate complete CFA cells before applying the camera matrix and
// transfer function. No full-size BGRA raster or demosaicing pass.
Image render_bayer_thumbnail(const Sensor& s,unsigned edge){
    verify(s.bayer&&s.width>=2&&s.height>=2&&!s.xtrans&&!s.super_ccd&&s.black.size()==1&&
           s.white[0]>s.black[0]&&s.samples.size()==std::size_t(s.width)*s.height);
    const unsigned step=std::max(1u,std::max(s.width,s.height)/(2*std::clamp(edge,1u,4096u)));
    const unsigned w=(s.width/2+step-1)/step,h=(s.height/2+step-1)/step;
    Image out{w,h,std::vector<std::uint8_t>(std::size_t(w)*h*4)};
    if(s.orientation>=5)std::swap(out.width,out.height);
    auto matrix=display(s.camera);
    const HighlightRecovery recover(s);
    rows(h,s.width*step*2,[&](unsigned begin,unsigned end){
        for(unsigned y=begin;y<end;++y)for(unsigned x=0;x<w;++x){
            const unsigned r1=std::min((y+1)*step,s.height/2),c1=std::min((x+1)*step,s.width/2);
            double total[4]{};
            for(unsigned r=y*step;r<r1;++r){
                auto a=s.samples.data()+2*r*s.width;
                auto b=a+s.width;
                for(unsigned c=x*step;c<c1;++c){
                    total[0]+=a[2*c];total[1]+=a[2*c+1];
                    total[2]+=b[2*c];total[3]+=b[2*c+1];
                }
            }
            double cells=double(r1-y*step)*(c1-x*step);
            Triple v{};
            for(unsigned k=0;k<4;++k)v[s.pattern[k]]+=std::max(0.,total[k]/cells-s.black[0])/(s.white[0]-s.black[0]);
            v[1]*=.5;
            recover(v);
            auto rgb=apply3(matrix,v);
            auto o=s.orientation;
            unsigned u=(o==2||o==3||o==7||o==8)?w-1-x:x,t=((o>=3&&o<=4)||o==6||o==7)?h-1-y:y;
            if(o>=5)std::swap(u,t);
            auto dst=out.pixels.data()+4*(std::size_t(t)*out.width+u);
            for(unsigned k=0;k<3;++k)dst[2-k]=srgb(float(rgb[k]));
            dst[3]=255;
        }
    });
    return out;
}
// A DNG thumbnail needs all sensor sites, but no full BGRA surface. Sum
// calibrated samples over output cells, normalizing each CFA channel before
// applying the camera transform. Use crop coordinates for odd CFA phases.
Image render_dng_thumbnail(const Sensor& s,unsigned edge,unsigned rows_out){
    verify(s.w && s.h && edge && !s.super_ccd);
    const unsigned step=std::max(s.xtrans?6u:1u,std::max(s.w,s.h)/edge);
    const unsigned w=rows_out?edge:std::max(1u,s.w/step),h=rows_out?rows_out:std::max(1u,s.h/step);
    verify(!rows_out||(w<=s.w&&h<=s.h&&w<=1024&&h<=1024));
    if(s.xtrans&&(s.w/w<6||s.h/h<6))return render(s);
    verify(!s.bayer || (s.w/w>=2 && s.h/h>=2));
    const bool mono=!s.bayer && s.channels==1;
    const auto transform=mono?identity:display(s.camera);
    const HighlightRecovery recover(s);
    const double exposure=std::exp2(s.camera.exposure);
    Image out{w,h,std::vector<std::uint8_t>(std::size_t(w)*h*4)};
    if(s.orientation>=5)std::swap(out.width,out.height);
    std::vector<Pixel> linear;
    // Only a geometric warp needs neighbours from the reduced linear
    // image. Point operations can finish the sample in the current row.
    if(s.warp)linear.resize(std::size_t(w)*h);
    const double sx=double(s.w)/w,sy=double(s.h)/h;
    const ProfileRender profile(s,transform,w,h);
    // Use identical per-site rounding for repeated levels in calibrated Bayer data.
    std::vector<float> levels;
    if(s.floating.empty()&&s.bayer&&!s.spatial()&&s.black.size()==1&&s.delta_h.empty()&&s.delta_v.empty()&&
       s.curves[0].empty()&&std::uint64_t(s.w)*s.h>=1024*1024){
        const double black=s.black[0],range=s.white[0]-black;
        verify(range>0);
        levels.resize(65536);
        for(unsigned i=0;i<levels.size();++i)levels[i]=float(std::clamp((i-black)/range,0.,1.));
    }
    // Parallelize by sensor work, even for a small requested thumbnail.
    rows(h,unsigned(std::uint64_t(s.w)*s.h/h),[&](unsigned begin,unsigned end){
        Lines samples(s);
        const bool plain=s.floating.empty() && s.bayer && !s.xtrans && !s.spatial() && s.black.size()==1 &&
            s.delta_h.empty() && s.delta_v.empty() && s.curves[0].empty();
        if(plain)verify(s.white[0]>s.black[0]);
        for(unsigned j=begin;j<end;++j){
            unsigned y0=s.y+unsigned(std::uint64_t(j)*s.h/h);
            unsigned y1=s.y+unsigned(std::uint64_t(j+1)*s.h/h);
            for(unsigned i=0;i<w;++i){
                unsigned x0=s.x+unsigned(std::uint64_t(i)*s.w/w);
                unsigned x1=s.x+unsigned(std::uint64_t(i+1)*s.w/w);
                Triple sum{};
                unsigned count[3]{};
                if(plain){
                    // Process equal CFA phases together. Keep the same per-site
                    // clipping and float conversion as the generic reader.
                    const double black=s.black[0],range=s.white[0]-black;
                    for(unsigned y=y0;y<y1;++y){
                        auto row=s.samples.data()+std::size_t(y)*s.width;
                        for(unsigned a=x0;a<x0+2;++a){
                            unsigned k=s.pattern[2*((y-s.top)&1)+((a-s.left)&1)];
                            double acc=0;
                            if(!levels.empty()){
                                for(unsigned x=a;x<x1;x+=2)acc+=levels[row[x]];
                            }else for(unsigned x=a;x<x1;x+=2)acc+=float(std::clamp((row[x]-black)/range,0.,1.));
                            sum[k]+=acc;
                            count[k]+=(x1-a+1)/2;
                        }
                    }
                }else for(unsigned y=y0;y<y1;++y)for(unsigned x=x0;x<x1;++x){
                    const auto phase=2*((y-s.top)&1)+((x-s.left)&1);
                    for(unsigned c=0;c<s.channels;++c){
                        const unsigned k=s.xtrans?s.mosaic6[6*((y-s.top)%6)+(x-s.left)%6]:
                            s.bayer?s.pattern[phase]:c;
                        sum[k]+=samples.level(x,y,c);
                        ++count[k];
                    }
                }
                if(mono)sum.fill(exposure*sum[0]/count[0]);
                else for(unsigned c=0;c<3;++c)sum[c]/=count[c];
                if(s.inverse_radius2&&!s.ordered_radial){
                    double dx=(x0+x1)*.5-s.center_x,dy=(y0+y1)*.5-s.center_y;
                    double r=(dx*dx+dy*dy)*s.inverse_radius2,gain=0;
                    for(unsigned k=5;k;--k)gain=r*(gain+s.radial[k-1]);
                    for(auto& v:sum)v=std::clamp(v*(1+gain),0.,1.);
                }
                if(!linear.empty()){
                    linear[std::size_t(j)*w+i]={float(sum[0]),float(sum[1]),float(sum[2])};
                    continue;
                }
                const bool corrected=s.rgb_gain.width||!s.colour.empty();
                Pixel sample{};
                if(corrected){
                    sample={float(sum[0]),float(sum[1]),float(sum[2])};
                    correct_rgb(s,(s.x-s.left)+(i+.5)*sx,(s.y-s.top)+(j+.5)*sy,sample,false);
                }else recover(sum);
                const auto o=s.orientation;
                unsigned u=(o==2||o==3||o==7||o==8)?w-1-i:i;
                unsigned v=(o==3||o==4||o==6||o==7)?h-1-j:j;
                if(o>=5)std::swap(u,v);
                auto dst=out.pixels.data()+4*(std::size_t(v)*out.width+u);
                if(s.profile.width){
                    if(!corrected)sample={float(sum[0]),float(sum[1]),float(sum[2])};
                    profile.write(dst,i,j,sample);
                }else if(corrected){
                    for(unsigned c=0;c<3;++c)
                        dst[2-c]=srgb(float(transform[3*c]*sample[0]+transform[3*c+1]*sample[1]+transform[3*c+2]*sample[2]));
                }else{
                    const auto rgb=apply3(transform,sum);
                    for(unsigned c=0;c<3;++c)dst[2-c]=srgb(float(rgb[c]));
                }
                dst[3]=255;
            }
        }
    });
    if(!linear.empty())rectify(s,linear,w,h,out);
    return out;
}
Image render_rggb_thumbnail(const Sensor& s){
    verify(s.bayer&&s.pattern==std::array<unsigned,4>{0,1,1,2}&&s.width%2==0&&s.height%2==0&&
           s.black.size()==1&&s.white[0]>s.black[0]&&s.samples.size()==std::size_t(s.width)*s.height);
    auto matrix=display(s.camera);
    std::array<float,9> m{};
    for(unsigned i=0;i<9;++i)m[i]=float(matrix[i]/(s.white[0]-s.black[0]));
    Image image{s.width/2,s.height/2,{}};
    image.pixels.resize(s.samples.size());
    auto black=float(s.black[0]);
    rows(image.height,image.width,[&](unsigned begin,unsigned end){
        for(unsigned y=begin;y<end;++y){
            auto in=s.samples.data()+2*y*s.width;
            auto dst=image.pixels.data()+4*y*image.width;
            for(unsigned x=0;x<image.width;++x,in+=2,dst+=4){
                float r=std::max(0.f,in[0]-black);
                float g=std::max(0.f,.5f*(in[1]+in[s.width])-black);
                float b=std::max(0.f,in[s.width+1]-black);
                for(unsigned k=0;k<3;++k)dst[2-k]=srgb(m[3*k]*r+m[3*k+1]*g+m[3*k+2]*b);
                dst[3]=255;
            }
        }
    });
    return image;
}
// Older RGBE and stacked sensors do not provide the usual DNG illuminant
// matrices. Estimate a display white from the upper tail of each layer.
// Even sampling positions keep the two lower-resolution Quattro layers
// aligned. Only the rendering matrix changes, never the unpacked samples.
static Matrix sensor_display(const Sensor& s){
    const bool sony=s.emerald_gain!=1;
    // RGBE has four phase offsets. Stacked sensors may report a single
    // common black level instead of repeating it once per channel.
    verify(sony?s.black.size()==4:(s.black.size()==1||s.black.size()==3));
    const unsigned step=std::max(2u,(std::max(s.w,s.h)/256u)&~1u);
    std::array<std::vector<unsigned>,3> levels;
    for(unsigned y=s.y;y+1<s.y+s.h;y+=step){
        for(unsigned x=s.x;x+1<s.x+s.w;x+=step){
            auto i=std::size_t(y)*s.width+x;
            if(sony){
                levels[0].push_back(s.samples[i+1]);
                double emerald=s.emerald_gain*(s.samples[i]-s.black[0])+s.black[0];
                levels[1].push_back(unsigned(std::max(0.,(s.samples[i+s.width+1]+emerald)*.5)));
                levels[2].push_back(s.samples[i+s.width]);
            }else{
                for(unsigned c=0;c<3;++c)levels[c].push_back(s.samples[3*i+c]);
            }
        }
    }
    Matrix result=sony?Matrix{1.5,-.45,-.05,-.15,1.35,-.20,-.05,-.35,1.40}
                      :Matrix{2.1,-1.3,.2,-.75,2.30,-.55,.10,-1.15,2.05};
    constexpr unsigned rgbSites[]{1,3,2};
    for(unsigned c=0;c<3;++c){
        auto& data=levels[c];
        verify(!data.empty());
        auto high=data.begin()+data.size()*98/100;
        std::nth_element(data.begin(),high,data.end());
        const double black=s.black[s.black.size()==1?0:(sony?rgbSites[c]:c)];
        double scale=std::clamp((sony?.90:.72)*(s.white[c]-black)/std::max(1.,*high-black),.25,sony?2.4:24.);
        for(unsigned j=0;j<3;++j)result[j*3+c]*=scale;
    }
    return result;
}
// Fit a global matrix and monotone display curve. Neither geometry nor detail is taken
// from the reference. Reject a stale preview using held-out patches.
static Matrix match_camera(const Sensor &s, const Image &guide, const Matrix &prior, Transfer &curve,
                           std::array<Transfer,3>* layers) {
    const unsigned w = guide.width, h = guide.height;
    if (w < 64 || h < 48 || s.w < 128 || s.h < 96)
        return prior;
    const bool sony = !s.stacked_rgb;
    const double aspect = double(s.w) / s.h;
    unsigned gw = w, gh = h, rw = s.w, rh = s.h;
    if (double(w) / h < aspect * .98) {
        // Sigma often pads the 3:2 image inside a 4:3 JPEG. Other cameras
        // save a center crop, so distinguish black bars from scene pixels.
        const unsigned inner = unsigned(w / aspect + .5);
        if (!inner || inner > h)
            return prior;
        auto bar = [&](unsigned row) {
            const auto p = guide.pixels.data() + 4 * row * w;
            unsigned dark = 0;
            for (unsigned x = 0; x < w; ++x)
                dark += p[x * 4] + p[x * 4 + 1] + p[x * 4 + 2] < 42;
            return dark * 10 >= 9 * w;
        };
        if (bar((h - inner) / 4) && bar(h - 1 - (h - inner) / 4))
            gh = inner;
        else
            rw = unsigned(double(s.h) * w / h);
    } else if (double(w) / h > aspect * 1.02)
        rh = unsigned(double(s.w) * h / w);
    if (rw < s.w / 2 || rh < s.h / 2)
        return prior;
    struct Patch {
        Triple raw{}, target{};
    };
    std::vector<Patch> patches;
    Lines lines(s);
    auto linear = [](double v) { return v <= .04045 ? v / 12.92 : std::pow((v + .055) / 1.055, 2.4); };
    for (unsigned j = 1; j < 23; ++j)
        for (unsigned i = 1; i < 31; ++i) {
            Patch patch;
            for (unsigned b = 0; b < 6; ++b)
                for (unsigned a = 0; a < 6; ++a) {
                    double u = (i + (a + .5) / 6) / 32, v = (j + (b + .5) / 6) / 24;
                    unsigned x = s.x + (((s.w - rw) / 2 + unsigned(rw * u)) & ~1u);
                    unsigned y = s.y + (((s.h - rh) / 2 + unsigned(rh * v)) & ~1u);
                    if (sony) {
                        patch.raw[0] += lines.level(x + 1, y, 0);
                        patch.raw[1] += .5 * (lines.level(x, y, 0) + lines.level(x + 1, y + 1, 0));
                        patch.raw[2] += lines.level(x, y + 1, 0);
                    } else
                        for (unsigned c = 0; c < 3; ++c)
                            patch.raw[c] += lines.level(x, y, c);
                    auto pixel = guide.pixels.data() +
                                 4 * (((h - gh) / 2 + unsigned(v * gh)) * w + (w - gw) / 2 + unsigned(u * gw));
                    for (unsigned c = 0; c < 3; ++c)
                        patch.target[c] += pixel[2 - c];
                }
            for (auto &c : patch.raw)
                c /= 36;
            for (auto &c : patch.target)
                c = linear(c / (255 * 36));
            if (*std::max_element(patch.target.begin(), patch.target.end()) < .975)
                patches.push_back(patch);
        }
    if (patches.size() < 120)
        return prior;
    Matrix fit = prior;
    auto error = [](const Patch &p, const Matrix &m) {
        auto prediction = apply3(m, p.raw);
        double sum = 0;
        for (unsigned c = 0; c < 3; ++c)
            sum += std::abs(std::sqrt(std::clamp(prediction[c], 0., 1.)) - std::sqrt(p.target[c]));
        return sum / 3;
    };
    for (unsigned pass = 0; pass < 3; ++pass) {
        Matrix gram{}, cross{};
        for (unsigned n = 0; n < patches.size(); ++n) {
            if (n % 4 == 0)
                continue;
            auto &p = patches[n];
            double weight = 1 / (.05 + p.target[1]);
            if (pass)
                weight *= std::min(1., .04 / std::max(.001, error(p, fit)));
            for (unsigned r = 0; r < 3; ++r)
                for (unsigned k = 0; k < 3; ++k) {
                    gram[3 * r + k] += weight * p.raw[r] * p.raw[k];
                    cross[3 * r + k] += weight * p.target[r] * p.raw[k];
                }
        }
        double penalty = std::max(.0005, (gram[0] + gram[4] + gram[8]) * .00012);
        for (unsigned i = 0; i < 9; ++i) {
            gram[i] += penalty * identity[i];
            cross[i] += penalty * prior[i];
        }
        fit = mul(cross, inverse(gram));
        for (auto v : fit)
            if (!std::isfinite(v) || std::abs(v) > 96)
                return prior;
    }
    double before = 0, after = 0;
    for (unsigned n = 0; n < patches.size(); n += 4) {
        before += error(patches[n], prior);
        after += error(patches[n], fit);
    }
    const auto matrix = after < before * .97 && after < .12 * ((patches.size()+3)/4) ? fit : prior;
    // Estimate a single shared tone curve in display space. Regularize
    // towards identity in poorly sampled regions and preserve both endpoints.
    constexpr unsigned bins=16;
    std::array<double,bins+1> residual{}, weight{}, knots{};
    auto visit=[&](bool validation, auto sample) {
        for(unsigned n=0;n<patches.size();++n) {
            if((n%4==0)!=validation) continue;
            auto rgb=apply3(matrix,patches[n].raw);
            for(unsigned k=0;k<3;++k)
                sample(srgb(float(rgb[k]))/255.,srgb(float(patches[n].target[k]))/255.);
        }
    };
    visit(false,[&](double x,double y) {
        if(x==0 || x==1) return;
        const unsigned i=unsigned(x*bins);
        for(unsigned k=i;k<=i+1;++k) {
            const double w=(1-std::abs(x*bins-k))/std::max(1.,std::abs(x-y)*8);
            residual[k]+=w*std::clamp(y-x,-.20,.20);
            weight[k]+=w;
        }
    });
    knots[bins]=1;
    for(unsigned i=1;i<bins;++i){
        double offset=(residual[i-1]+2*residual[i]+residual[i+1])/
                      (24+weight[i-1]+2*weight[i]+weight[i+1]);
        knots[i]=std::clamp(double(i)/bins+offset,knots[i-1]+.25/bins,1-.25*(bins-i)/bins);
    }
    auto mapped=[&](double v){
        const auto i=std::min(unsigned(v*bins),bins-1);
        return knots[i]+(knots[i+1]-knots[i])*(v*bins-i);
    };
    double baseline=0,corrected=0,bias=0,newBias=0;
    visit(true,[&](double x,double y) {
        bias+=x-y;newBias+=mapped(x)-y;
        baseline+=std::abs(x-y);
        corrected+=std::abs(mapped(x)-y);
    });
    const auto samples=3*((patches.size()+3)/4);
    // Avoid a tonal change when the improvement is within quantization noise.
    if(baseline-corrected>samples*2./255 && std::abs(newBias)<std::abs(bias) && corrected<baseline*.88 && corrected<.105*3*((patches.size()+3)/4)) {
        for(unsigned i=0;i<curve.size();++i){
            double x=double(i)/(curve.size()-1);
            curve[i]=std::uint8_t(255*mapped(x<=.0031308?12.92*x:1.055*std::pow(x,1/2.4)-.055)+.5);
        }
    }
    if(layers){
        camera_tone::Curves response;
        const auto improve=camera_tone::refine(response,[&](bool check,auto accept){
            for(unsigned n=0;n<patches.size();++n)if((n%4==0)==check){
                auto v=apply3(matrix,patches[n].raw);
                for(unsigned k=0;k<3;++k)
                    accept(k,srgb(float(v[k]),curve),srgb(float(patches[n].target[k])));
            }
        });
        for(unsigned k=0;k<3;++k){
            auto& table=(*layers)[k];
            if(!improve)table=curve;
            else for(unsigned i=0;i<table.size();++i)
                table[i]=std::uint8_t(std::lround(response[k](curve[i])));
        }
    }
    return matrix;
}
void combine_pentax(Sensor& s,const std::array<std::vector<std::uint16_t>,4>& frames){
    const unsigned w=s.width,h=s.height;
    verify(w>=4&&h>=4&&std::uint64_t(w)*h<=40ull*1024*1024&&s.bayer&&s.channels==1&&
           s.pattern==std::array<unsigned,4>{0,1,1,2}&&!(s.left%2||s.top%2)&&
           !s.black.empty()&&s.white[0]>s.black[0]&&
           std::all_of(s.black.begin(),s.black.end(),[&](double b){return b==s.black.front();}));
    for(auto& f:frames)verify(f.size()==std::size_t(w)*h);
    s.samples.resize(std::size_t(w)*h*3);
    // Physical sensor positions relative to exposure zero are (0,0),
    // (0,1), (1,1), (1,0). Reflect the last site with matching CFA phase.
    rows(h,w,[&](unsigned first,unsigned last){
        for(unsigned y=first;y<last;++y){
            unsigned v=y+1<h?y+1:y-1;
            auto dst=s.samples.data()+3*y*w;
            for(unsigned x=0;x<w;++x,dst+=3){
                unsigned u=x+1<w?x+1:x-1;
                unsigned q=(y%2)*2+x%2;
                unsigned values[4];
                values[q]=frames[0][y*w+x];
                values[q^2]=frames[1][v*w+x];
                values[q^3]=frames[2][v*w+u];
                values[q^1]=frames[3][y*w+u];
                // A disagreement between the two green measurements can
                // indicate motion. In that case interpolate locally from
                // the first exposure instead of averaging moving objects.
                if(unsigned(std::abs(int(values[1])-int(values[2])))>64+(values[1]+values[2])/12){
                    const auto& a=frames[0];
                    unsigned l=x?x-1:1,t=y?y-1:1;
                    values[q^1]=(a[y*w+l]+a[y*w+u]+1)/2;
                    values[q^2]=(a[t*w+x]+a[v*w+x]+1)/2;
                    values[q^3]=(a[t*w+l]+a[t*w+u]+a[v*w+l]+a[v*w+u]+2)/4;
                    if(q==1||q==2)values[q^3]=values[q];
                }
                dst[0]=std::uint16_t(values[0]);dst[1]=std::uint16_t((values[1]+values[2]+1)/2);
                dst[2]=std::uint16_t(values[3]);
            }
        }
    });
    s.black_w=s.black_h=1;s.black.assign(3,double(s.black.front()));
    s.white.fill(s.white[0]);s.channels=3;s.bayer=false;
}

Image render(const Sensor &s, const Image *guide) {
    bool mono=!s.bayer&&s.channels==1;
    auto transform=mono?identity:(s.stacked_rgb||s.emerald_gain!=1)?sensor_display(s):display(s.camera);
    std::optional<Transfer> custom;
    std::unique_ptr<std::array<Transfer,3>> layers;
    if(guide&&(s.stacked_rgb||s.emerald_gain!=1)){
        if(s.stacked_rgb&&s.subsampled_rg){
            layers=std::make_unique<std::array<Transfer,3>>();
            layers->fill(standard_curve());
        }
        transform=match_camera(s,*guide,transform,custom.emplace(standard_curve()),layers.get());
    }
    const auto &curve=custom?*custom:standard_curve();
    const Transfer* channel[3]={&curve,&curve,&curve};
    if(layers)for(unsigned k=0;k<3;++k)channel[k]=&(*layers)[k];
    std::array<float,9> m{};
    for(unsigned i=0;i<9;++i)m[i]=static_cast<float>(transform[i]);
    float exposure=float(std::exp2(s.camera.exposure));
    // D1X photosites are twice as tall as they are wide. Interpolate
    // the intermediate scanline in linear light, before the sRGB transfer.
    const unsigned height=s.half_pitch_x?2*s.h:s.h;
    const ProfileRender profile(s,transform,s.w,height);
    Image out{s.w,height,{}};
    if(s.orientation>=5)std::swap(out.width,out.height);
    out.pixels.resize(std::size_t(s.w)*height*4);
    std::vector<Pixel> linear;
    // A gain map alone needs no second full-frame linear raster.
    if(s.warp)linear.resize(std::size_t(s.w)*height);
    std::optional<Diamond> diamond;
    if(s.super_ccd)diamond.emplace(s);
    // Amortize the exact double-to-float normalization over the frame.
    // Keep per-site calibration for DNG gain maps, curves and RGBE.
    std::vector<float> levels;
    if(s.floating.empty()&&s.bayer&&!diamond&&s.black.size()==1&&!s.spatial()&&s.emerald_gain==1&&
       s.delta_h.empty()&&s.delta_v.empty()&&s.curves[0].empty()&&std::uint64_t(s.w)*s.h>=1024*1024){
        const double black=s.black[0],range=s.white[0]-black;
        verify(range>0);
        levels.resize(65536);
        for(unsigned i=0;i<levels.size();++i)levels[i]=float(std::clamp((i-black)/range,0.,1.));
    }
    // Two black levels per row, alternating with CFA phase. Keep the
    // same normalization and rounding as level() for every 16-bit input.
    std::vector<float> phases;
    if(s.floating.empty()&&s.bayer&&!diamond&&!s.spatial()&&s.emerald_gain==1&&s.black.size()==4&&
       s.black_w==2&&s.black_h==2&&s.delta_h.empty()&&s.delta_v.empty()&&
       s.curves[0].empty()&&std::uint64_t(s.w)*s.h>=1024*1024){
        phases.resize(4*65536);
        for(unsigned p=0;p<4;++p){
            const double black=s.black[p],range=s.white[0]-black;
            verify(range>0);
            for(unsigned i=0;i<65536;++i)
                phases[p*65536+i]=float(std::clamp((i-black)/range,0.,1.));
        }
    }
    // Linear DNG and merged Pixel Shift can have different per-channel
    // endpoints and response curves. Tabulate the exact level() arithmetic
    // once, leaving spatial operations and orientation in the normal path.
    std::array<std::vector<float>,3> channels;
    if(s.floating.empty()&&!s.bayer&&!s.stacked_rgb&&!s.subsampled_rg&&s.channels>=3&&s.black.size()==s.channels&&
       s.black_w==1&&s.black_h==1&&!s.spatial()&&s.delta_h.empty()&&s.delta_v.empty()&&
       std::uint64_t(s.w)*s.h>=1024*1024){
        for(unsigned c=0;c<3;++c){
            const double black=s.black[c],range=s.white[c]-black;
            verify(range>0);
            channels[c].resize(65536);
            for(unsigned i=0;i<65536;++i){
                float v=float(std::clamp((i-black)/range,0.,1.));
                if(!s.curves[c].empty())v=s.curves[c][unsigned(v*65535+.5f)];
                channels[c][i]=v;
            }
        }
    }
    const HighlightRecovery recover(s);
    rows(height,s.w,[&](unsigned begin,unsigned end){
        Lines lines(s);
        lines.levels=levels;lines.phases=phases;
        unsigned radius=s.xtrans?2:1;
        if(s.bayer&&!s.super_ccd){
            const unsigned start=s.y+(s.half_pitch_x?begin/2:begin);
            for(unsigned t=std::max(s.top+radius,start)-radius;t<std::min(s.bottom,start+radius);++t)
                lines.load(t);
        }
        for(unsigned j=begin;j<end;++j){
            unsigned y=s.y+(s.half_pitch_x?j/2:j);
            if(s.bayer&&!s.super_ccd&&y+radius<s.bottom)lines.load(y+radius);
            if(s.half_pitch_x&&y+2<s.bottom)lines.load(y+2);
            // Foveon uses a constant black level per sensor layer.
            // Avoid the generic per-site DNG calibration and modulo work.
            // Hoist the orientation transform out of each camera row.
            // Offset each pixel from the row origin so reversed scans
            // never create a pointer before the beginning of the image.
            const auto orientation=s.orientation;
            const bool reverse=orientation==2||orientation==3||orientation==7||orientation==8;
            const bool bottom=orientation==3||orientation==4||orientation==6||orientation==7;
            const unsigned start=reverse?s.w-1:0,destination=bottom?height-1-j:j;
            const std::ptrdiff_t step=(reverse?-4:4)*(orientation>=5?std::ptrdiff_t(out.width):1);
            auto first=out.pixels.data()+4*(orientation>=5?std::size_t(start)*out.width+destination:
                                                          std::size_t(destination)*out.width+start);
            auto write=[&](unsigned i,const Pixel& v){
                auto dst=first+step*i;
                for(unsigned k=0;k<3;++k)dst[2-k]=srgb(m[k*3]*v[0]+m[k*3+1]*v[1]+m[k*3+2]*v[2],*channel[k]);
                dst[3]=255;
            };
            if(!decode_policy.scalar&&!channels[0].empty()&&s.profile.width&&s.profile.gamma==1&&
               s.profile.weights[3]==0&&s.channels==3&&!s.warp&&!s.inverse_radius2&&!s.rgb_gain.width&&
               s.colour.empty()&&!s.half_pitch_x){
                auto q=s.samples.data()+(std::size_t(y)*s.width+s.x)*3;
                if(s.profile.tone.empty())profile.scan<false>(q,channels.data(),j,s.w,first,step);
                else profile.scan<true>(q,channels.data(),j,s.w,first,step);
                continue;
            }
            if (s.stacked_rgb) {
                const auto pixels = s.samples.data();
                float black[3],scale[3];
                for(unsigned k=0;k<3;++k){
                    black[k]=float(s.black[s.black.size()==1?0:k]);
                    verify(s.white[k]>black[k]);
                    scale[k]=1.f/float(s.white[k]-black[k]);
                }
                auto row = [&](unsigned r) { return pixels + 3 * std::size_t(r) * s.width; };
                auto level = [&](unsigned v,unsigned k) { return std::clamp((float(v) - black[k]) * scale[k], 0.f, 1.f); };
                auto src=row(y)+3*s.x;
                if(!s.subsampled_rg){
                    for(unsigned i=0;i<s.w;++i,src+=3)
                        write(i,{level(src[0],0),level(src[1],1),level(src[2],2)});
                    continue;
                }
                // Quattro stores red and green on an even two-pixel grid.
                // Carry the right column into the next pair. At a horizontal
                // or vertical midpoint there are only two different sites.
                struct Site { float r,g; int blue; };
                auto load=[&](const std::uint16_t* p){return Site{level(p[0],0),level(p[1],1),p[2]};};
                const int threshold=std::max(4,int((s.white[2]-black[2])/32));
                auto guide=[](float average,float nearest){
                    return std::abs(nearest-average)>.015625f?nearest:average;
                };
                auto midpoint=[&](Site a,Site b,int blue,bool horizontal){
                    // Keep the order of the four-tap sum for exact rounding.
                    auto mean=[&](float l,float r){
                        return horizontal?.25f*(l+r+l+r):.25f*(l+l+r+r);
                    };
                    Pixel v{mean(a.r,b.r),mean(a.g,b.g),level(blue,2)};
                    const auto left=std::abs(a.blue-blue),right=std::abs(b.blue-blue);
                    if(4*std::min(left,right)+threshold<std::max(left,right)){
                        const auto& nearest=left<right?a:b;
                        v[0]=guide(v[0],nearest.r);v[1]=guide(v[1],nearest.g);
                    }
                    return v;
                };
                auto center=[&](Site a,Site b,Site c,Site d,int blue){
                    Pixel v{.25f*(a.r+b.r+c.r+d.r),.25f*(a.g+b.g+c.g+d.g),level(blue,2)};
                    auto l=std::abs(a.blue-blue),r=std::abs(b.blue-blue);
                    auto u=std::abs(c.blue-blue),z=std::abs(d.blue-blue);
                    int nearValue=std::min({l,r,u,z}),farValue=std::max({l,r,u,z});
                    if(4*nearValue+threshold<farValue){
                        // Require contrast in the sparse layer too. A
                        // blue-only edge must not invent red or green.
                        float red=0,green=0,n=0;
                        auto include=[&](Site site,int distance){
                            if(distance<=nearValue+threshold/2){red+=site.r;green+=site.g;n+=1;}
                        };
                        include(a,l);include(b,r);include(c,u);include(d,z);
                        v[0]=guide(v[0],red/n);v[1]=guide(v[1],green/n);
                    }
                    return v;
                };
                // The X3F reader checks even origins and storage dimensions.
                auto top=row(y&~1u)+3*s.x;
                auto l=load(top);
                if(!(y&1)){
                    for(unsigned i=0;i<s.w;i+=2){
                        write(i,{l.r,l.g,level(l.blue,2)});
                        if(i+1==s.w)break;
                        auto r=s.x+i+2<s.width?load(top+3*i+6):l;
                        write(i+1,midpoint(l,r,src[3*i+5],true));
                        l=r;
                    }
                }else{
                    auto bottom=row(std::min(y+1,s.height-2))+3*s.x;
                    auto u=load(bottom);
                    for(unsigned i=0;i<s.w;i+=2){
                        write(i,midpoint(l,u,src[3*i+2],false));
                        if(i+1==s.w)break;
                        auto r=s.x+i+2<s.width?load(top+3*i+6):l;
                        auto z=s.x+i+2<s.width?load(bottom+3*i+6):u;
                        write(i+1,center(l,r,u,z,src[3*i+5]));
                        l=r;u=z;
                    }
                }
                continue;
            }
            // Ordinary Bayer rows share their interpolation neighbourhood.
            // Keep the original float operation order and the same transfer LUT.
            if(s.bayer&&!diamond&&!s.half_pitch_x&&!s.inverse_radius2&&!s.rgb_gain.width&&s.colour.empty()&&linear.empty()){
                if(s.xtrans){
                    for(unsigned i=0;i<s.w;++i){
                        auto v=lines.fuji(s.x+i,y);
                        recover(v);write(i,v);
                    }
                    continue;
                }
                auto a=lines.line(y==s.top?y+1:y-1);
                auto b=lines.line(y);
                auto d=lines.line(y+1==s.bottom?y-1:y+1);
                // The chromatic site and its horizontal green neighbour
                // always alternate, including odd active-area offsets.
                const unsigned phase=((y-s.top)&1)*2+((s.x-s.left)&1);
                auto pair=[&]<int c>(){
                    unsigned i=0;
                    auto green=[&](){auto v=lines.bayer<1,c>(s.x+i,y,a,b,d);recover(v);write(i++,v);};
                    auto color=[&](){auto v=lines.bayer<c>(s.x+i,y,a,b,d);recover(v);write(i++,v);};
                    if(s.pattern[phase]==1)green();
                    if(!decode_policy.scalar&&s.directional&&s.emerald_gain==1&&a!=d){
                        if(s.x+i==s.left&&i+1<s.w){color();green();}
                        while(i+8<=s.w&&s.x+i+8<s.right){
                            const auto x=s.x+i;
                            if(bayer_rows::block<c>(a+x,b+x,d+x,recover.enabled,m.data(),
                                                     curve.data(),first+step*i,step))i+=8;
                            else for(unsigned j=0;j<4;++j){color();green();}
                        }
                    }
                    while(i+1<s.w){color();green();}
                    if(i<s.w)color();
                };
                const auto c=s.pattern[phase]==1?s.pattern[phase^1]:s.pattern[phase];
                if(!c)pair.template operator()<0>();
                else pair.template operator()<2>();
                continue;
            }
            for(unsigned i=0;i<s.w;++i){
                unsigned x=s.x+i;
                Pixel v{};
                if(diamond)v=diamond->sample(i,j);
                else if(s.bayer)v=s.xtrans?lines.fuji(x,y):lines.mosaic(x,y);
                else if(!channels[0].empty()){
                    const auto src=s.samples.data()+(std::size_t(y)*s.width+x)*s.channels;
                    for(unsigned c=0;c<3;++c)v[c]=channels[c][src[c]];
                }
                else if(mono)v.fill(lines.level(x,y,0)*exposure);
                else for(unsigned c=0;c<3;++c)v[c]=lines.level(x,y,c);
                recover(v);
                if(s.half_pitch_x&&(j&1)&&y+1<s.bottom){
                    auto next=lines.mosaic(x,y+1);
                    for(unsigned k=0;k<3;++k)v[k]=.5f*(v[k]+next[k]);
                }
                if(s.inverse_radius2&&!s.ordered_radial){
                    double dx=x+.5-s.center_x,dy=y+.5-s.center_y;
                    double r=(dx*dx+dy*dy)*s.inverse_radius2;
                    double gain=0;
                    for(unsigned k=5;k;--k)gain=r*(gain+s.radial[k-1]);
                    for(auto& channel:v)channel=std::clamp(channel*float(1+gain),0.f,1.f);
                }
                if((s.rgb_gain.width||!s.colour.empty())&&!s.warp){
                    correct_rgb(s,x-s.left+.5,y-s.top+.5,v,false);
                    const auto o=s.orientation;
                    unsigned u=(o==2||o==3||o==7||o==8)?s.w-1-i:i,t=(o==3||o==4||o==6||o==7)?height-1-j:j;
                    if(o>=5)std::swap(u,t);
                    auto dst=out.pixels.data()+4*(std::size_t(t)*out.width+u);
                    if(s.profile.width){profile.write(dst,i,j,v);continue;}
                    for(unsigned c=0;c<3;++c)
                        dst[2-c]=srgb(float(transform[3*c]*v[0]+transform[3*c+1]*v[1]+transform[3*c+2]*v[2]));
                    dst[3]=255;
                    continue;
                }
                if(!linear.empty()){
                    linear[std::size_t(j)*s.w+i]=v;
                    continue;
                }
                auto o=s.orientation;
                unsigned u=(o==2||o==3||o==7||o==8)?s.w-1-i:i;
                unsigned t=(o==3||o==4||o==6||o==7)?height-1-j:j;
                if(o>=5)std::swap(u,t);
                auto p=out.pixels.data()+(std::size_t(t)*out.width+u)*4;
                if(s.profile.width){profile.write(p,i,j,v);continue;}
                for(unsigned k=0;k<3;++k)p[2-k]=srgb(m[k*3]*v[0]+m[k*3+1]*v[1]+m[k*3+2]*v[2],curve);
                p[3]=255;
            }
        }
    });
    if(!linear.empty())rectify(s,linear,s.w,height,out);
    return out;
}
}
