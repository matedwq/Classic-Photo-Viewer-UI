#include "av1_restoration.hpp"
#include "av1_prefilter_frame.hpp"
#include "av1_sgr.hpp"
#include <iostream>
#include <algorithm>
namespace {
void check(bool v){if(!v)throw std::runtime_error("AV1 restoration mismatch");}
template<class F>void reject(F f){try{f();}catch(const std::runtime_error&){return;}throw std::runtime_error("AV1 restoration accepted invalid input");}
}
int main(){try{
    std::array<std::uint8_t,128> zero{},ones;ones.fill(255);
    cpv::Av1RestorationState s,t;
    cpv::Av1RangeDecoder d(zero,true),e(ones,false);
    auto u=s.read_unit(d,2,0,0,0);
    check(u.type==0&&s.counts()[0]==1&&t.counts()[0]==0);
    u=t.read_unit(e,2,0,0,0);check(u.type==1&&u.wiener==std::array<int,6>{-5,-23,-17,-5,-23,-17});
    cpv::Av1RangeDecoder chroma(ones,false);cpv::Av1RestorationState ct;
    u=ct.read_unit(chroma,2,1,0,0);check(u.type==1&&u.wiener==std::array<int,6>{0,-23,-17,0,-23,-17});
    cpv::Av1RangeDecoder sg(ones,false);
    u=t.read_unit(sg,1,2,0,0);check(u.type==2&&u.sgr_set==15&&u.sgr[0]==-96&&u.sgr[1]==95);
    cpv::Av1Sequence seq;seq.mono=1;cpv::Av1FramePrefix f;f.width=f.upscaled_width=200;f.height=200;f.mi_rows=f.mi_cols=50;
    cpv::Av1FilterHeader h;h.restoration_type[0]=2;h.restoration_size[0]=64;
    cpv::Av1RangeDecoder geo(zero,false);cpv::Av1RestorationState gs;
    auto units=cpv::read_av1_restoration(geo,gs,seq,f,h,16,16);check(units.size()==1&&units[0].row==1&&units[0].col==1);
    units=cpv::read_av1_restoration(geo,gs,seq,f,h,48,48);check(units.empty());
    reject([&]{(void)cpv::read_av1_restoration(geo,gs,seq,f,h,1,0);});
    h.restoration_size[0]=63;reject([&]{(void)cpv::read_av1_restoration(geo,gs,seq,f,h,0,0);});
    reject([&]{(void)gs.read_unit(geo,4,0,0,0);});
    // 95 pixels merges the final <half unit into the first unit;
    // 96 pixels has a separate 32-pixel last unit.
    cpv::Av1Sequence ms;ms.mono=1;
    cpv::Av1FramePrefix mf;mf.width=mf.upscaled_width=95;mf.height=120;mf.superres_denom=8;
    cpv::Av1FilterHeader mh;mh.restoration_type[0]=2;mh.restoration_size[0]=64;
    std::vector<cpv::Av1RestorationUnit> mu(2);
    mu[0].type=1;mu[0].wiener={3,-7,15,3,-7,15};mu[1].row=1;mu[1].type=1;mu[1].wiener={1,2,3,4,5,6};
    const auto stripes=cpv::av1_wiener_stripes(ms,mf,mh,mu);
    check(stripes.size()==2&&stripes[0].width==95&&stripes[0].height==56&&stripes[0].edges==8&&
          stripes[1].y==56&&stripes[1].height==64&&stripes[1].edges==4&&stripes[1].coefficients==mu[1].wiener);
    mu.pop_back();reject([&]{cpv::av1_wiener_stripes(ms,mf,mh,mu);});
    mu.push_back(mu[0]);reject([&]{cpv::av1_wiener_stripes(ms,mf,mh,mu);});
    // Switchable map: adjacent Wiener/SGR units and a NONE unit;
    // reuse the same validated geometry for both filters.
    mf.width=mf.upscaled_width=160;mf.height=57;mh.restoration_type[0]=1;
    std::vector<cpv::Av1RestorationUnit> mixed(3);
    mixed[0].type=1;mixed[0].wiener={3,-7,15,3,-7,15};
    mixed[1].col=1;mixed[1].type=2;mixed[1].sgr_set=10;mixed[1].sgr={0,31};
    mixed[2].col=2;
    const auto both=cpv::av1_restoration_stripes(ms,mf,mh,mixed);
    check(both.wiener.size()==2&&both.sgr.size()==2);
    check(both.sgr[0].x==64&&both.sgr[0].y==0&&both.sgr[0].width==64&&both.sgr[0].height==56&&
          both.sgr[0].edges==11&&both.sgr[1].y==56&&both.sgr[1].height==1&&both.sgr[1].edges==7&&
          both.sgr[0].set==10&&both.sgr[1].weights==mixed[1].sgr);
    mixed[1].sgr[0]=1;reject([&]{cpv::av1_restoration_stripes(ms,mf,mh,mixed);});
    mixed[1].sgr={-32,94};mixed[1].sgr_set=14;reject([&]{cpv::av1_restoration_stripes(ms,mf,mh,mixed);});
    mixed[1].sgr[1]=95;check(cpv::av1_restoration_stripes(ms,mf,mh,mixed).sgr.size()==2);
    mixed[1].sgr_set=16;reject([&]{cpv::av1_restoration_stripes(ms,mf,mh,mixed);});
    mixed[1].sgr_set=15;mh.restoration_type[0]=2;reject([&]{cpv::av1_restoration_stripes(ms,mf,mh,mixed);});
    // Different pre/post pixels, horizontal unit edge, first stripe
    // with a single visible row below it (must duplicate that row).
    cpv::Av1RestorationInput in;
    auto& pre=in.deblocked;pre.sequence.depth=8;pre.sequence.mono=1;pre.plane_count=1;
    pre.frame.width=pre.frame.upscaled_width=16;pre.frame.height=57;
    auto& plane=pre.planes[0];plane.width=16;plane.height=57;plane.stride=16;plane.padded_height=64;
    plane.pixels.resize(16*64,250);
    for(unsigned y=0;y<57;++y)for(unsigned x=0;x<16;++x)plane.pixels[y*16+x]=y+x;
    in.cdef=pre;for(unsigned y=0;y<57;++y)for(unsigned x=0;x<16;++x)in.cdef.planes[0].pixels[y*16+x]+=100;
    cpv::Av1WienerStripe stripe{0,8,0,8,56,9,{}};
    auto halo=cpv::av1_wiener_halo(in,stripe);check(halo.size()==14*62);
    check(halo[0]==105&&halo[3]==108&&halo[13]==115);
    check(halo[59*14]==61&&halo[60*14]==61&&halo[61*14]==61);
    stripe.y=56;stripe.height=1;stripe.edges=5;halo=cpv::av1_wiener_halo(in,stripe);
    check(halo[0]==59&&halo[14]==59&&halo[28]==60&&halo[42]==161&&halo[84]==161);
    cpv::Av1SgrStripe sgr{0,8,56,8,1,5,6,{-32,31}};
    check(cpv::av1_sgr_halo(in,sgr)==halo);
    sgr.y=0;sgr.height=56;sgr.edges=9;
    const auto sh=cpv::av1_sgr_halo(in,sgr);
    check(sh.size()==14*62&&sh[0]==105&&sh[59*14]==61&&sh[61*14]==61);
    sgr.edges=8;reject([&]{cpv::av1_sgr_halo(in,sgr);});
    sgr.edges=9;sgr.set=16;reject([&]{cpv::av1_sgr_halo(in,sgr);});
    sgr.set=10;reject([&]{cpv::av1_sgr_halo(in,sgr);});
    stripe.edges=4;reject([&]{cpv::av1_wiener_halo(in,stripe);});
    const auto original=in.cdef.planes[0].pixels;
    check(cpv::av1_wiener_frame(in).planes[0].pixels==original);
    in.wiener={{0,0,0,8,56,10,{3,-7,15,3,-7,15}},{0,8,0,8,56,9,{3,-7,15,3,-7,15}}};
    const auto filtered=cpv::av1_wiener_frame(in).planes[0].pixels;
    check(filtered!=original&&in.cdef.planes[0].pixels==original);
    for(unsigned y=56;y<64;++y)for(unsigned x=0;x<16;++x)check(filtered[y*16+x]==original[y*16+x]);
    std::reverse(in.wiener.begin(),in.wiener.end());
    check(cpv::av1_wiener_frame(in).planes[0].pixels==filtered);
    in.wiener.push_back(in.wiener.front());reject([&]{cpv::av1_wiener_frame(in);});
    // SGR uses immutable sources even when the adjacent Wiener map is active.
    in.wiener={{0,0,0,8,56,10,{3,-7,15,3,-7,15}}};
    const auto pre_original=in.deblocked.planes[0].pixels;
    check(cpv::av1_sgr_frame(in).planes[0].pixels==original);
    in.sgr={{0,8,0,8,56,9,6,{-32,31}},{0,8,56,8,1,5,14,{-32,95}}};
    auto expected=original;
    for(const auto& b:in.sgr){
        const auto v=cpv::av1_sgr_filter(cpv::av1_sgr_halo(in,b),b.width,b.height,8,b.set,b.weights);
        for(unsigned y=0;y<b.height;++y)
            std::copy_n(v.begin()+y*b.width,b.width,expected.begin()+(b.y+y)*16+b.x);
    }
    check(cpv::av1_sgr_frame(in).planes[0].pixels==expected);
    check(in.deblocked.planes[0].pixels==pre_original&&in.cdef.planes[0].pixels==original);
    for(unsigned y=0;y<64;++y)for(unsigned x=0;x<16;++x)
        if(x<8||y>=57)check(expected[y*16+x]==original[y*16+x]);
    std::reverse(in.sgr.begin(),in.sgr.end());
    check(cpv::av1_sgr_frame(in).planes[0].pixels==expected);
    in.sgr.push_back(in.sgr.front());reject([&]{cpv::av1_sgr_frame(in);});
    in.sgr.pop_back();in.sgr.front().set=16;reject([&]{cpv::av1_sgr_frame(in);});
    // Mixed frame: same-plane adjacent filters, NONE tail and padding.
    in.sgr.front().set=14;
    const auto w_only=cpv::av1_wiener_frame(in).planes[0].pixels;
    const auto s_only=cpv::av1_sgr_frame(in).planes[0].pixels;
    auto combined=original;
    for(unsigned y=0;y<57;++y)for(unsigned x=0;x<16;++x)
        combined[y*16+x]=x>=8?s_only[y*16+x]:y<56?w_only[y*16+x]:original[y*16+x];
    check(cpv::av1_restored_frame(in).planes[0].pixels==combined);
    std::reverse(in.sgr.begin(),in.sgr.end());
    check(cpv::av1_restored_frame(in).planes[0].pixels==combined);
    check(in.deblocked.planes[0].pixels==pre_original&&in.cdef.planes[0].pixels==original);
    auto w_saved=in.wiener;auto s_saved=in.sgr;
    in.sgr.clear();check(cpv::av1_restored_frame(in).planes[0].pixels==w_only);
    in.wiener.clear();check(cpv::av1_restored_frame(in).planes[0].pixels==original);
    in.sgr=s_saved;check(cpv::av1_restored_frame(in).planes[0].pixels==s_only);
    in.wiener=w_saved;
    // Cross-type overlapping ownership must reject, even if each partial
    // filter map is individually legal.
    in.wiener.push_back({0,8,0,8,56,9,{3,-7,15,3,-7,15}});
    reject([&]{cpv::av1_restored_frame(in);});
    in.wiener=w_saved;in.sgr.push_back({0,4,0,8,56,11,6,{-32,31}});
    reject([&]{cpv::av1_restored_frame(in);});
    in.sgr=s_saved;in.sgr.front().height=1;
    reject([&]{cpv::av1_restored_frame(in);});
    // Compact visible 10-bit 4:2:0 planes, odd dimensions and distinct padding.
    cpv::Av1PrefilterFrame padded;padded.sequence.depth=10;padded.sequence.sx=1;padded.sequence.sy=1;
    padded.sequence.primaries=9;padded.sequence.transfer=16;padded.sequence.matrix=9;
    padded.frame.width=padded.frame.upscaled_width=5;padded.frame.height=3;
    padded.frame.render_width=7;padded.frame.render_height=4;padded.plane_count=3;
    for(unsigned p=0;p<3;++p){
        auto& a=padded.planes[p];a.width=p?3:5;a.height=p?2:3;
        a.stride=8;a.padded_height=4;a.pixels.assign(32,65535);
        for(unsigned y=0;y<a.height;++y)for(unsigned x=0;x<a.width;++x)a.pixels[y*8+x]=100*p+10*y+x;
    }
    const auto compact=cpv::av1_compact_raster(padded,false);
    check(compact.plane_count==3&&!compact.grain_pending&&compact.sequence.primaries==9&&
          compact.sequence.transfer==16&&compact.frame.render_width==7);
    for(unsigned p=0;p<3;++p){
        const auto& a=compact.planes[p];check(a.samples.size()==a.width*a.height);
        for(unsigned y=0;y<a.height;++y)for(unsigned x=0;x<a.width;++x)check(a.samples[y*a.width+x]==100*p+10*y+x);
    }
    padded.sequence.film_grain=1;check(cpv::av1_compact_raster(padded,true).grain_pending);
    padded.planes[1].pixels[0]=1024;reject([&]{cpv::av1_compact_raster(padded,false);});
    padded.planes[1].pixels[0]=100;padded.planes[1].stride=2;reject([&]{cpv::av1_compact_raster(padded,false);});
    reject([&]{cpv::decode_av1_native_raster({});});
    // Coded 5x3 420 -> 9x3 display. MI samples are valid and distinct;
    // allocation slack and non-visible bottom rows remain poisoned.
    padded.planes[1].stride=8;padded.sequence.superres=1;
    for(unsigned p=0;p<3;++p){
        auto& a=padded.planes[p];
        const unsigned mi_width=p?4:8;
        for(unsigned y=0;y<a.height;++y)for(unsigned x=a.width;x<mi_width;++x)
            a.pixels[y*a.stride+x]=700;
    }
    padded.frame.use_superres=1;padded.frame.superres_denom=14;padded.frame.upscaled_width=9;
    const auto up=cpv::av1_upscale_cdef_frame(padded);
    check(up.upscaled&&up.frame.width==5&&up.frame.upscaled_width==9&&up.planes[0].width==9&&up.planes[1].width==5);
    auto alternate=padded;alternate.planes[0].pixels[5]=100;
    check(cpv::av1_upscale_cdef_frame(alternate).planes[0].pixels!=up.planes[0].pixels);
    const auto out=cpv::av1_compact_raster(up,false);
    check(out.planes[0].samples.size()==27&&out.planes[1].samples.size()==10);
    reject([&]{cpv::av1_upscale_cdef_frame(up);});
    reject([&]{cpv::av1_compact_raster(padded,false);});
    auto scaled_frame=mf;auto scaled_seq=ms;
    scaled_seq.superres=1;scaled_frame.use_superres=1;scaled_frame.superres_denom=16;
    scaled_frame.width=80;scaled_frame.upscaled_width=160;
    mh.restoration_type[0]=1;mixed[1].sgr_set=10;mixed[1].sgr={0,31};
    const auto sr_stripes=cpv::av1_restoration_stripes(scaled_seq,scaled_frame,mh,mixed);
    check(sr_stripes.wiener.size()==2&&sr_stripes.sgr.size()==2&&sr_stripes.sgr[0].x==64&&sr_stripes.sgr[0].width==64);
    cpv::Av1RestorationInput sr_input;sr_input.deblocked=up;sr_input.cdef=up;
    sr_input.wiener.push_back({0,0,0,9,3,0,{3,-7,15,3,-7,15}});
    check(cpv::av1_restored_frame(sr_input).planes[0].pixels.size()==27);
    sr_input.deblocked.upscaled=false;
    reject([&]{cpv::av1_restored_frame(sr_input);});
    std::cout<<"AV1 restoration: CDF isolation, Wiener/SGR coefficients, unit geometry and bounds PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
