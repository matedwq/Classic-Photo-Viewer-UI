#include "av1_raster_prediction.hpp"
#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
namespace {
constexpr unsigned side=144,stride=152;
using cpv::Av1PredictionPlane;
using cpv::av1_predict_raster_intra;
void check(bool v){if(!v)throw std::runtime_error("AV1 raster prediction test");}
template<class F>void reject(F f){try{f();}catch(const std::runtime_error&){return;}throw std::runtime_error("invalid raster prediction accepted");}
struct Fixture{
    std::array<std::uint16_t,stride*side> raster;
    std::array<std::uint8_t,side/4*side/4> ready{};
    std::array<std::uint16_t,side> saved;
    Av1PredictionPlane plane;
    unsigned x,y;
    Fixture(unsigned d,unsigned w,unsigned h,unsigned k,unsigned seed):
        plane{raster,side,side,stride,ready,4,4,0,0,{}},
        x(k==0||k==1?4:8),y(k==0||k==2?4:8){
        const unsigned aw=k==5?std::max(4u,w/2):k==6?std::min(2*w,w+4):2*w;
        const unsigned ah=k==5?std::max(4u,h/2):k==6?std::min(2*h,h+4):2*h;
        plane.tile_x1=x+aw;plane.tile_y1=y+ah;
        raster.fill(65535);saved.fill(65535);
        const auto value=[=](unsigned px,unsigned py,unsigned salt){
            return static_cast<std::uint16_t>((px*73+py*151+(px*py)*17+seed*29+salt*53)&((1u<<d)-1));
        };
        const bool tr=k==4||k==6||k==7,bl=k==4||k==6;
        const auto mark=[&](unsigned px,unsigned py){ready[(py/4)*(side/4)+px/4]=1;};
        if(y>4)for(unsigned i=0;i<std::min(tr?2*w:w,aw);++i){
            raster[(y-1)*stride+x+i]=value(x+i,y-1,0);
            saved[x+i]=value(x+i,y-1,1);
            mark(x+i,y-1);
        }
        if(x>4)for(unsigned i=0;i<std::min(bl?2*h:h,ah);++i){
            raster[(y+i)*stride+x-1]=value(x-1,y+i,0);
            mark(x-1,y+i);
        }
        if(x>4&&y>4){
            raster[(y-1)*stride+x-1]=value(x-1,y-1,0);
            saved[x-1]=value(x-1,y-1,1);
            mark(x-1,y-1);
        }
        if(k==7)plane.saved_top=saved;
    }
};
void self_test(){
    std::array<std::uint16_t,16> out{};
    Fixture f(8,4,4,0,0);
    const auto a=av1_predict_raster_intra(f.plane,8,f.x,f.y,4,4,0,0,false,false,true,false,out);
    check(a.mode==cpv::Av1PreparedMode::dc_mid&&std::all_of(out.begin(),out.end(),[](auto v){return v==128;}));
    Fixture g(8,4,4,4,1);
    av1_predict_raster_intra(g.plane,8,g.x,g.y,4,4,3,0,true,true,true,false,out);
    g.ready.fill(0);out.fill(65535);
    reject([&]{av1_predict_raster_intra(g.plane,8,g.x,g.y,4,4,3,0,true,true,true,false,out);});
    check(std::all_of(out.begin(),out.end(),[](auto v){return v==65535;}));
    reject([&]{av1_predict_raster_intra(f.plane,8,0,0,4,4,0,0,false,false,false,false,out);});
    reject([&]{av1_predict_raster_intra(f.plane,8,f.x,f.y,4,4,13,0,false,false,false,false,out);});
    reject([&]{av1_predict_raster_intra(f.plane,8,f.x,f.y,4,4,0,0,false,false,false,false,std::span(out).first(15));});
    auto bad=f.plane;bad.stride=0;
    reject([&]{av1_predict_raster_intra(bad,8,f.x,f.y,4,4,0,0,false,false,false,false,out);});
    std::cout<<"AV1 raster prediction: tile bounds and unready reference rejection PASS\n";
}
void external(const char* in,const char* out){
    std::ifstream src(std::filesystem::path(in),std::ios::binary);
    std::ofstream dst(std::filesystem::path(out),std::ios::binary|std::ios::trunc);
    check(bool(src)&&bool(dst));
    std::array<std::uint16_t,4096> o{};
    unsigned d,w,h,m,k,filter,sm,seed,n=0;int delta;
    while(src>>d){
        check(bool(src>>w>>h>>m>>delta>>k>>filter>>sm>>seed)&&
            (d==8||d==10||d==12)&&w>=4&&w<=64&&h>=4&&h<=64&&k<8&&filter<=1&&sm<=1);
        Fixture f(d,w,h,k,seed);
        auto block=std::span(o).first(w*h);
        const auto a=av1_predict_raster_intra(f.plane,d,f.x,f.y,w,h,m,delta,
            k==4||k==6||k==7,k==4||k==6,filter!=0,sm!=0,block);
        dst<<"P "<<static_cast<unsigned>(a.mode)<<' '<<a.angle;
        for(auto v:block)dst<<' '<<v;
        dst<<'\n';++n;
    }
    check(src.eof()&&n>0&&bool(dst));dst.close();check(bool(dst));
    std::cout<<"AV1 external raster prediction: "<<n<<" blocks\n";
}
}
int main(int argc,char** argv){
    try{if(argc==4&&std::string(argv[1])=="--external-vectors")external(argv[2],argv[3]);
        else{check(argc==1);self_test();}return 0;}
    catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
