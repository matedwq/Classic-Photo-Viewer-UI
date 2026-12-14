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
    reject([&]{av1_predict_raster_intra(f.plane,8,f.x,f.y,4,4,13,5,false,false,false,false,out);});
    reject([&]{av1_predict_raster_intra(f.plane,8,f.x,f.y,4,4,0,0,false,false,false,false,std::span(out).first(15));});
    auto bad=f.plane;bad.stride=0;
    reject([&]{av1_predict_raster_intra(bad,8,f.x,f.y,4,4,0,0,false,false,false,false,out);});
    // Decoded-leaf adapter: compare direct and metadata-routed pixels,
    // including chroma-specific smooth state and zero-alpha CfL fallback.
    cpv::Av1Sequence seq;seq.depth=8;seq.intra_edge_filter=1;seq.sx=seq.sy=1;
    Fixture h(8,4,4,4,3);
    cpv::Av1LeafPrefix leaf;leaf.geometry={2,2,1,1,1,1,63};
    leaf.modes.y_mode=8;leaf.modes.angle_y=1;leaf.smooth_y=true;
    cpv::Av1ResidualTx tx{0,2,2,0,1,1,4,4};
    std::array<std::uint16_t,16> direct{},adapted{};
    auto m=cpv::av1_raster_intra_params(seq,leaf,tx);
    check(m.coded_mode==8&&m.delta==1&&m.filter&&m.smooth&&m.top_right&&m.bottom_left);
    av1_predict_raster_intra(h.plane,8,8,8,4,4,8,1,true,true,true,true,direct);
    cpv::av1_predict_decoded_intra(h.plane,seq,leaf,tx,adapted);check(direct==adapted);
    leaf.geometry={5,5,1,1,1,1,63};leaf.modes.has_chroma=1;leaf.modes.uv_mode=13;
    leaf.modes.alpha_u=0;leaf.modes.alpha_v=1;leaf.smooth_uv=false;
    tx={1,2,2,0,1,1,4,4};
    m=cpv::av1_raster_intra_params(seq,leaf,tx);
    check(m.coded_mode==0&&m.delta==0&&!m.smooth&&m.filter);
    av1_predict_raster_intra(h.plane,8,8,8,4,4,0,0,true,true,true,false,direct);
    cpv::av1_predict_decoded_intra(h.plane,seq,leaf,tx,adapted);check(direct==adapted);
    tx.plane=2;reject([&]{cpv::av1_raster_intra_params(seq,leaf,tx);});
    tx.plane=1;leaf.tools.u={1,2};reject([&]{cpv::av1_raster_intra_params(seq,leaf,tx);});leaf.tools.u.clear();
    leaf.modes.use_intrabc=1;reject([&]{cpv::av1_raster_intra_params(seq,leaf,tx);});leaf.modes.use_intrabc=0;
    tx={0,5,5,0,1,1,4,4};leaf.tools.filter_mode=0;
    reject([&]{cpv::av1_raster_intra_params(seq,leaf,tx);});
    seq.filter_intra=1;leaf.modes.y_mode=0;leaf.modes.angle_y=0;
    leaf.geometry={2,2,1,1,1,1,63};tx={0,2,2,0,1,1,4,4};
    // Explicitly poison unused extension cells even though permissions are set.
    h.ready[(8/4-1)*(side/4)+3]=0;
    h.ready[3*(side/4)+8/4-1]=0;
    for(int mode=0;mode<5;++mode){
        leaf.tools.filter_mode=mode;
        m=cpv::av1_raster_intra_params(seq,leaf,tx);
        check(m.coded_mode==13&&m.delta==mode&&m.top_right&&m.bottom_left);
        av1_predict_raster_intra(h.plane,8,8,8,4,4,13,mode,false,false,true,true,direct);
        auto result=cpv::av1_predict_decoded_intra(h.plane,seq,leaf,tx,adapted);
        check(result.mode==cpv::Av1PreparedMode::filter&&result.angle==mode&&direct==adapted);
    }
    leaf.tools.filter_mode=5;reject([&]{cpv::av1_raster_intra_params(seq,leaf,tx);});
    leaf.tools.filter_mode=0;leaf.modes.y_mode=1;
    reject([&]{cpv::av1_raster_intra_params(seq,leaf,tx);});
    std::cout<<"AV1 decoded filter intra adapter: five modes, no extension reads PASS\n";
    std::cout<<"AV1 decoded intra adapter: luma/chroma context and special-path rejection PASS\n";
    std::cout<<"AV1 raster prediction: tile bounds and unready reference rejection PASS\n";
}
// Real predictor replay: original raw reference border samples from the
// independent decoder, not its prepared/replicated edges or output pixels.
void real_filter(const char* in,const char* out){
    std::ifstream src(std::filesystem::path(in),std::ios::binary);
    std::ofstream dst(std::filesystem::path(out),std::ios::binary|std::ios::trunc);
    check(bool(src)&&bool(dst));
    unsigned d,w,h,mode,ht,hl,aw,ah,saved,c,n=0;
    while(src>>d){
        check(bool(src>>w>>h>>mode>>ht>>hl>>aw>>ah>>saved>>c)&&
            (d==8||d==10||d==12)&&w>=4&&w<=32&&h>=4&&h<=32&&
            aw>=4&&aw<=w&&ah>=4&&ah<=h&&aw%4==0&&ah%4==0&&
            mode<5&&ht<=1&&hl<=1&&saved<=ht&&c<(1u<<d));
        constexpr unsigned sw=44,ss=48;
        std::array<std::uint16_t,ss*sw> raster;
        std::array<std::uint16_t,sw> top;
        std::array<std::uint8_t,sw/4*sw/4> ready{};
        std::array<std::uint16_t,1024> outblock;
        raster.fill(65535);top.fill(65535);outblock.fill(65535);
        const unsigned x=hl?8:4,y=ht?8:4;
        auto mark=[&](unsigned px,unsigned py){ready[(py/4)*(sw/4)+px/4]=1;};
        auto read=[&](){unsigned v;check(bool(src>>v)&&v<(1u<<d));return static_cast<std::uint16_t>(v);};
        if(ht)for(unsigned i=0;i<aw;++i){
            const auto v=read();
            if(saved)top[x+i]=v;else raster[(y-1)*ss+x+i]=v;
            mark(x+i,y-1);
        }
        if(hl)for(unsigned i=0;i<ah;++i){
            raster[(y+i)*ss+x-1]=read();mark(x-1,y+i);
        }
        if(ht&&hl){
            if(saved)top[x-1]=static_cast<std::uint16_t>(c);
            else raster[(y-1)*ss+x-1]=static_cast<std::uint16_t>(c);
            mark(x-1,y-1);
        }
        Av1PredictionPlane p{raster,sw,sw,ss,ready,4,4,x+aw,y+ah,{}};
        if(saved)p.saved_top=top;
        cpv::Av1Sequence seq;seq.depth=d;seq.filter_intra=1;
        cpv::Av1LeafPrefix leaf;leaf.geometry={y/4,x/4,w/4,h/4,aw/4,ah/4,63};
        leaf.modes.y_mode=0;leaf.tools.filter_mode=static_cast<int>(mode);
        unsigned size=0;
        for(;size<19;++size){
            const auto g=cpv::av1_coeff_geometry(size);
            if(g.width==w&&g.height==h)break;
        }
        check(size<19);
        cpv::Av1ResidualTx tx{0,y/4,x/4,size,aw/4,ah/4,w,h};
        auto block=std::span(outblock).first(w*h);
        auto result=cpv::av1_predict_decoded_intra(p,seq,leaf,tx,block);
        check(result.mode==cpv::Av1PreparedMode::filter&&result.angle==static_cast<int>(mode));
        dst<<"P 13 "<<mode;for(auto v:block)dst<<' '<<v;dst<<'\n';++n;
    }
    check(src.eof()&&n>0&&bool(dst));dst.close();check(bool(dst));
    std::cout<<"AV1 real filter intra border replay: "<<n<<" blocks\n";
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
        else if(argc==4&&std::string(argv[1])=="--real-filter")real_filter(argv[2],argv[3]);
        else{check(argc==1);self_test();}return 0;}
    catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
