#include "av1_palette_map.hpp"
#include <algorithm>
#include <iostream>
namespace {void check(bool x){if(!x)throw std::runtime_error("AV1 palette map mismatch");}}
int main(){try{
    std::array<std::uint8_t,2048> zero{},ones;ones.fill(255);
    cpv::Av1Sequence s;s.depth=8;s.sx=s.sy=1;
    cpv::Av1FramePrefix f;f.mi_cols=3;f.mi_rows=3;
    cpv::Av1FirstBlock b;b.mi_width=b.mi_height=4;
    cpv::Av1IntraTools t;
    for(unsigned n=2;n<=8;++n){
        t.y.assign(n,0);t.u.assign(n,0);t.v.assign(n,0);
        for(bool adapt:{false,true}){
            cpv::Av1RangeDecoder d(zero,adapt);
            auto a=cpv::read_av1_palette_maps(d,s,f,b,t,0,0);
            check(a.y.width==16&&a.y.height==16&&a.y.visible_width==12&&a.y.visible_height==12&&a.y.indices.size()==256);
            check(a.uv.width==8&&a.uv.height==8&&a.uv.visible_width==6&&a.uv.visible_height==6&&a.uv.indices.size()==64);
            check(std::all_of(a.y.indices.begin(),a.y.indices.end(),[](unsigned x){return x==0;})&&std::all_of(a.uv.indices.begin(),a.uv.indices.end(),[](unsigned x){return x==0;}));
            cpv::Av1RangeDecoder e(ones,adapt);
            a=cpv::read_av1_palette_maps(e,s,f,b,t,0,0);
            check(a.y.indices.front()==n-1);
            for(const auto* m:{&a.y,&a.uv})for(unsigned row=0;row<m->height;++row)for(unsigned col=0;col<m->width;++col){
                check(m->indices[row*m->width+col]<n);
                check(m->indices[row*m->width+col]==m->indices[std::min(row,m->visible_height-1)*m->width+std::min(col,m->visible_width-1)]);
            }
        }
    }
    t={};t.deferred_intrabc=true;cpv::Av1RangeDecoder d(zero,false);
    check(cpv::read_av1_palette_maps(d,s,f,b,t,0,0).deferred_intrabc&&d.state().symbols==0);
    t={};check(cpv::read_av1_palette_maps(d,s,f,b,t,0,0).y.indices.empty()&&d.state().symbols==0);
    t.y={0};bool bad=false;try{(void)cpv::read_av1_palette_maps(d,s,f,b,t,0,0);}catch(const std::runtime_error&){bad=true;}check(bad);
    t.y={0,1};bad=false;try{cpv::Av1RangeDecoder small(zero,false,1);(void)cpv::read_av1_palette_maps(small,s,f,b,t,0,0);}catch(const std::runtime_error&){bad=true;}check(bad);
    std::cout<<"AV1 palette maps: sizes 2..8, Y/UV, clipping, padding, adaptation and bounds PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
