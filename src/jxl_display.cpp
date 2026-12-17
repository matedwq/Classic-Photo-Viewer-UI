#include "jxl_transform.hpp"
namespace cpv::jxl {
namespace {
int edge(int i,int n){if(unsigned(i)<unsigned(n))return i;
    i=std::abs(i<0?i+1:i)%(n*2);
    return i<n?i:2*n-i-1;}
void filter(Grid& grid,int w,int,const Frame& f,const List<float>& strength){
    if(!f.epf&&!f.gab)return;
    Grid next(grid.size());
    auto at=[&](int x,int y)->const Pixel&{return grid[edge(y,int(f.h))*w+edge(x,int(f.w))];};
    if(f.gab){
        constexpr float orth=.115169525f,diag=.061248592f;
        for(int y=0;y<int(f.h);y++)for(int x=0;x<int(f.w);x++){
            Pixel accum=at(x,y);
            for(int dy=-1;dy<=1;++dy)for(int dx=-1;dx<=1;++dx)if(dx||dy){
                auto& pixel=at(x+dx,y+dy);
                for(int c=0;c<3;c++)accum[c]+=(dx&&dy?diag:orth)*pixel[c];
            }
            for(auto& v:accum)v/=1+4*(orth+diag);
            next[y*w+x]=accum;
        }
        next.swap(grid);
    }
    if(!f.epf)return;
    constexpr int offsets[][2]={{0,0},{0,-1},{0,1},{-1,0},{1,0},{0,-2},{0,2},{-2,0},{2,0},{1,1},{1,-1},{-1,1},{-1,-1}};
    for(int pass=f.epf==3?0:1;pass<=(f.epf>=2?2:1);++pass){
        for(int y=0;y<int(f.h);y++)for(int x=0;x<int(f.w);x++){
            float sigma=strength[(y/8)*(w/8)+x/8];
            Pixel center=at(x,y);
            if(sigma>=.3f){
                float slope=1.93309524f*(pass==0?.9f:pass==1?1.f:6.5f)/sigma;
                if(x%8==0||y%8==0||x%8==7||y%8==7)slope*=2.f/3;
                float total=1;
                for(int k=1;k<=(pass==0?12:4);k++){
                    auto [dx,dy]=offsets[k];
                    float cost=0;
                    for(int j=0;j<=(pass==2?0:4);j++){
                        auto [u,v]=offsets[j];
                        const auto& a=at(x+u,y+v);const auto& b=at(x+dx+u,y+dy+v);
                        cost+=40*std::abs(a[0]-b[0])+5*std::abs(a[1]-b[1])+3.5f*std::abs(a[2]-b[2]);
                    }
                    float wt=std::max(0.f,1-cost*slope);
                    const auto& p=at(x+dx,y+dy);
                    total+=wt;
                    for(int c=0;c<3;c++)center[c]+=wt*p[c];
                }
                for(auto& v:center)v/=total;
            }
            next[y*w+x]=center;
        }
        grid.swap(next);
    }
}
uint8_t srgb(float x){
    require(std::isfinite(x),"Nonfinite JPEG XL colour");
    if(x<=0)return 0;
    if(x>=1)return 255;
    return uint8_t(std::min(255.f,.5f+255*(x<=.0031308f?12.92f*x:1.055f*std::pow(x,1.f/2.4f)-.055f)));
}
}
Image display(Grid& grid,const Frame& f,const JxlInfo& info,const Plane* alpha,const List<float>& strength){
    unsigned w=(f.w+7)&~7u,h=(f.h+7)&~7u;
    filter(grid,int(w),int(h),f,strength);
    Image out{f.w,f.h,{}};out.pixels.resize(size_t(f.w)*f.h*4);
    constexpr float matrix[3][3]={{-3.65885129f,2.71292305f,1.94592824f},{-3.25414738f,4.41877039f,-.164623f},{11.0315669f,-9.86694392f,-.164623f}};
    auto expand=[](float v){v+=.155954201f;return v*v*v-.003793073255f;};
    for(unsigned y=0;y<f.h;y++)for(unsigned x=0;x<f.w;x++){
        auto [a,b,c]=grid[y*w+x];
        Pixel lms{expand(b+a),expand(b-a),expand(c)};
        unsigned i=y*f.w+x;
        float opacity=alpha?std::clamp(float(alpha->data.at(i))/((1u<<info.alpha)-1),0.f,1.f):1.f;
        auto p=out.pixels.data()+4*i;
        p[3]=uint8_t(.5f+255*opacity);
        for(unsigned channel=0;channel<3;channel++){
            auto& m=matrix[channel];float v=m[0]*lms[0]+m[1]*lms[1]+m[2]*lms[2];
            if(info.associated&&opacity>0)v/=opacity;
            p[channel]=srgb(v);
        }
    }
    return out;
}
}
