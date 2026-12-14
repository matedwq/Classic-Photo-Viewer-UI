#include "av1_cfl_prediction.hpp"
#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>
namespace {
using namespace cpv;
void check(bool b){if(!b)throw std::runtime_error("AV1 CfL check");}
template<class F>void reject(F f){try{f();}catch(const std::runtime_error&){return;}throw std::runtime_error("invalid CfL accepted");}
void self_test(){
    std::array<std::uint16_t,64> y{};std::array<std::int16_t,16> a{};
    std::array<std::uint16_t,17> out{};auto dst=std::span(out).first(16);
    for(unsigned d:{8u,10u,12u})for(unsigned sx:{0u,1u})for(unsigned sy=0;sy<=sx;++sy){
        y.fill(static_cast<std::uint16_t>((1u<<d)-1));
        av1_cfl_ac(d,sx,sy,4,4,4,4,y,4u<<sx,a);
        check(std::all_of(a.begin(),a.end(),[](auto v){return v==0;}));
        out.fill(65535);av1_predict_cfl(d,4,4,-16,a,{},{},dst);
        check(std::all_of(dst.begin(),dst.end(),[=](auto v){return v==(1u<<(d-1));}));
        check(out[16]==65535);
    }
    for(unsigned i=0;i<16;++i)y[i]=static_cast<std::uint16_t>(i);
    av1_cfl_ac(8,0,0,4,4,4,4,y,4,a);
    check(a[0]==-60&&a[15]==60);
    av1_predict_cfl(8,4,4,16,a,{},{},dst);check(dst[0]==113&&dst[15]==143);
    a.fill(0);a[0]=-32;a[1]=32;
    av1_predict_cfl(8,4,4,1,a,{},{},dst);check(dst[0]==127&&dst[1]==129);
    a[0]=-2040;a[1]=2040;av1_predict_cfl(8,4,4,16,a,{},{},dst);check(dst[0]==0&&dst[1]==255);
    std::array<std::uint16_t,4> top{0,0,0,1},left{1,1,1,0};
    av1_predict_cfl(8,4,4,0,a,top,left,dst);check(dst[0]==1&&dst[15]==1);
    out.fill(65535);a[0]=2041;reject([&]{av1_predict_cfl(8,4,4,0,a,top,left,dst);});check(out[0]==65535);
    reject([&]{av1_cfl_ac(8,0,1,4,4,4,4,y,4,a);});
    reject([&]{av1_cfl_ac(8,1,1,4,4,4,4,std::span(y).first(63),8,a);});
    reject([&]{av1_cfl_ac(8,0,0,4,4,0,4,y,4,a);});
    reject([&]{av1_predict_cfl(8,4,4,17,a,{},{},dst);});
    std::cout<<"AV1 CfL AC, DC, signed rounding, clipping and bounds PASS\n";
}
void real_cfl(const char* in,const char* out){
    std::ifstream f(std::filesystem::path(in),std::ios::binary);
    std::ofstream o(std::filesystem::path(out),std::ios::binary|std::ios::trunc);
    check(bool(f)&&bool(o));
    unsigned plane,r,c,d,sx,sy,w,h,vw,vh,aw,ah,pw,ph,pvw,pvh,tw,th,ht,hl,saved,n=0;
    int alpha;
    auto size_for=[](unsigned w,unsigned h){
        for(unsigned i=0;i<19;++i){auto g=av1_coeff_geometry(i);if(g.width==w&&g.height==h)return i;}
        throw std::runtime_error("CfL replay TX size");
    };
    while(f>>plane){
        check(bool(f>>r>>c>>d>>sx>>sy>>w>>h>>vw>>vh>>aw>>ah>>alpha>>pw>>ph>>pvw>>pvh>>tw>>th>>ht>>hl>>saved)&&
            plane>=1&&plane<=2&&(d==8||d==10||d==12)&&sx<=1&&sy<=sx&&w>=4&&w<=32&&h>=4&&h<=32&&
            vw>=4&&vw<=w&&vh>=4&&vh<=h&&aw>=4&&aw<=w&&ah>=4&&ah<=h&&ht<=1&&hl<=1&&saved<=ht);
        constexpr unsigned yw=96,ys=100,uw=48,us=52;
        std::array<std::uint16_t,ys*yw> y; y.fill(65535);
        std::array<std::uint16_t,us*uw> uv;uv.fill(65535);
        std::array<std::uint16_t,uw> top;top.fill(65535);
        std::array<std::uint8_t,yw/4*yw/4> yr{};
        std::array<std::uint8_t,uw/4*uw/4> ur{};
        std::array<std::int16_t,1024> a{};
        std::array<std::uint16_t,1024> p{};
        const unsigned x=hl?8:4,cy=ht?8:4,lx=x<<sx,ly=cy<<sy,lw=vw<<sx,lh=vh<<sy;
        auto read=[&](){unsigned v;check(bool(f>>v)&&v<(1u<<d));return static_cast<std::uint16_t>(v);};
        for(unsigned j=0;j<lh;++j)for(unsigned i=0;i<lw;++i){
            y[(ly+j)*ys+lx+i]=read();yr[((ly+j)/4)*(yw/4)+(lx+i)/4]=1;
        }
        if(ht)for(unsigned i=0;i<aw;++i){
            const auto v=read();if(saved)top[x+i]=v;else uv[(cy-1)*us+x+i]=v;
            ur[((cy-1)/4)*(uw/4)+(x+i)/4]=1;
        }
        if(hl)for(unsigned i=0;i<ah;++i){
            uv[(cy+i)*us+x-1]=read();ur[((cy+i)/4)*(uw/4)+(x-1)/4]=1;
        }
        Av1PredictionPlane yp{y,yw,yw,ys,yr,4u<<sx,4u<<sy,(x+aw)<<sx,(cy+ah)<<sy,{}};
        Av1PredictionPlane up{uv,uw,uw,us,ur,4,4,x+aw,cy+ah,{}};
        if(saved)up.saved_top=top;
        Av1Sequence s;s.depth=d;s.sx=sx;s.sy=sy;
        Av1LeafPrefix l;l.geometry={(cy/4<<sy)+(r&sy),(x/4<<sx)+(c&sx),pw,ph,pvw,pvh,63};
        l.modes.has_chroma=1;l.modes.uv_mode=13;
        if(plane==1)l.modes.alpha_u=alpha;else l.modes.alpha_v=alpha;
        l.tx.size=size_for(tw,th);l.tx.width=tw;l.tx.height=th;
        Av1ResidualTx t{plane,cy/4,x/4,size_for(w,h),aw/4,ah/4,w,h};
        const auto par=av1_cfl_params(s,l,t);
        check(par.vw==vw&&par.vh==vh&&par.w==w&&par.h==h&&par.alpha==alpha);
        auto ac=std::span(a).first(w*h);auto dst=std::span(p).first(w*h);
        av1_predict_decoded_cfl(yp,up,s,l,t,ac,dst);
        // Negative readiness test: same geometry, a missing reconstructed luma cell.
        if(n==0){
            yr[(ly/4)*(yw/4)+lx/4]=0;
            reject([&]{av1_predict_decoded_cfl(yp,up,s,l,t,ac,dst);});
            yr[(ly/4)*(yw/4)+lx/4]=1;
        }
        o<<"C";for(auto v:ac)o<<' '<<v;for(auto v:dst)o<<' '<<v;o<<'\n';++n;
    }
    check(f.eof()&&n&&bool(o));o.close();check(bool(o));
    std::cout<<"AV1 real CfL raster replay: "<<n<<" blocks\n";
}
void external(const char* in,const char* out){
    std::ifstream f(std::filesystem::path(in),std::ios::binary);
    std::ofstream o(std::filesystem::path(out),std::ios::binary|std::ios::trunc);
    check(bool(f)&&bool(o));
    unsigned d,sx,sy,w,h,vw,vh,mode,count=0;int alpha;
    while(f>>d){
        check(bool(f>>sx>>sy>>w>>h>>vw>>vh>>mode>>alpha)&&sx<=1&&sy<=sx&&w>=4&&w<=32&&h>=4&&h<=32&&vw>=4&&vw<=w&&vh>=4&&vh<=h&&mode<4);
        const unsigned stride=vw<<sx;
        std::vector<std::uint16_t> y(stride*(vh<<sy)),top(w),left(h);
        for(auto& v:y)check(bool(f>>v));for(auto& v:top)check(bool(f>>v));for(auto& v:left)check(bool(f>>v));
        std::array<std::int16_t,1024> a{};std::array<std::uint16_t,1024> p{};
        auto ac=std::span(a).first(w*h);auto dst=std::span(p).first(w*h);
        av1_cfl_ac(d,sx,sy,w,h,vw,vh,y,stride,ac);
        av1_predict_cfl(d,w,h,alpha,ac,std::span(top).first(mode&1?w:0),std::span(left).first(mode&2?h:0),dst);
        o<<"C";for(auto v:ac)o<<' '<<v;for(auto v:dst)o<<' '<<v;o<<'\n';++count;
    }
    check(f.eof()&&count&&bool(o));o.close();check(bool(o));
    std::cout<<"AV1 external CfL: "<<count<<" blocks\n";
}
}
int main(int argc,char** argv){try{
    if(argc==4&&std::string(argv[1])=="--external-vectors")external(argv[2],argv[3]);
    else if(argc==4&&std::string(argv[1])=="--real-cfl")real_cfl(argv[2],argv[3]);
    else{check(argc==1);self_test();}return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
