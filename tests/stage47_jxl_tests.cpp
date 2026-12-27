#include "jxl_transform.hpp"
#include "decode_policy.hpp"
#include <iostream>

namespace {
#include "stage37_fixtures.inc"
using namespace cpv::jxl;
void check(bool ok){require(ok,"JPEG XL stage 47 check");}
void close(float a,float b){check(std::abs(a-b)<0.000001f);}
void modes(){
    cpv::JxlInfo j;
    j.extras=2;
    Patch patch{};
    // Use a second extra channel as the opacity. The first remains untouched.
    for(unsigned mode=4;mode<=7;++mode){
        PatchPixel a{.5f,.25f,.75f,.6f,.25f},b{.25f,.5f,.125f,.2f,.5f};
        patch.ops[0]=patch.ops[2]={uint8_t(mode),1,false};
        blendPatch(patch,j,3,a,b);
        close(b[0],mode==4?.35f:mode==5?.3f:mode==6?.375f:.625f);
        close(b[3],.2f);
        close(b[4],mode<6?.625f:mode==6?.5f:.25f);
    }
    j.premultiplied[1]=true;
    PatchPixel a{.25f,0,0,0,.25f},b{.5f,0,0,0,.5f};
    patch.ops[0]=patch.ops[2]={4,1,false};
    blendPatch(patch,j,3,a,b);
    close(b[0],.625f);close(b[4],.625f);
    patch.ops[0]={3,0,true};
    a[0]=1.5f;
    blendPatch(patch,j,3,a,b);
    close(b[0],.625f);
}
void nested(){
    cpv::JxlInfo info;
    info.alpha=info.extraDepth[0]=8;info.extras=1;
    Frame f;
    std::array<Reference,4> refs;
    f.w=f.h=f.outputW=f.outputH=8;f.gab=false;f.epf=0;f.slot=2;f.sources=&refs;
    f.reference=f.encoded=true;
    Grid grid(64,Pixel{.021f,.35f,-.05f});
    Plane alpha{8,8,List<int>(64,128)};
    auto run=[&]{return display(grid,f,info,&alpha,{},0,1,std::span<const Plane>(&alpha,1));};
    run();
    auto& ref=refs[2];
    check(ref.nativeXYB&&ref.floating&&ref.planes.size()==4);
    // The output reuses its own source slot. Keep unquantised alpha across
    // the second and third frame, even at a non-integral 8-bit sample.
    grid.assign(64,Pixel{.011f,.15f,.01f});
    Patch patch{2,0,0,8,8,0,0};
    patch.ops[0].mode=patch.ops[1].mode=4;
    f.copies.push_back(patch);
    run();
    const float a=128.f/255,opacity=a+a*(1-a);
    close(std::bit_cast<float>(ref.planes.at(3).data.at(63)),opacity);
    close(grid[0][1],(.35f*a+.15f*a*(1-a))/opacity);
    f.reference=f.encoded=false;
    f.copies.front().ops[0].mode=f.copies.front().ops[1].mode=1;
    auto expected=grid;
    grid.assign(64,Pixel{});
    auto out=run();
    check(expected==grid);
    check(out.pixels.size()==256&&out.pixels[3]==uint8_t(.5f+255*opacity));
    f.copies.clear();
    alpha.data.assign(64,192);
    check(run().pixels==out.pixels);
}
void deepLayers(){
    // Use a valid header, then feed the compositor one 12-bit pixel per layer.
    Reader reader(progressive);
    auto& info=reader.info;
    info=cpv::JxlInfo{};
    info.width=info.height=1;info.xyb=false;
    info.depth=info.alpha=info.extraDepth[0]=12;info.extras=1;
    Frame f;
    f.w=f.h=1;f.slot=1;f.last=false;
    auto layer=[&](unsigned mode,int channel,int alpha){
        f.color=f.opacity=Blend{mode,1,false};
        Planes values(4,Plane{1,1,{channel}});
        values.back().data[0]=alpha;
        return reader.composeChannels(f,std::move(values));
    };
    layer(0,4095,4095);
    layer(2,0,1365); // 2/3
    layer(1,4095,0); // 5/3, must not saturate here
    layer(4,1365,4095);
    f.last=true;
    const auto im=layer(3,1365,1365);
    check(im.pixels==List<uint8_t>({170,170,170,255}));
}
void prefix(){
    Code code;
    code.build({1,2,3,4,5,6,7,8,9,9});
    for(unsigned i=0;i<10;++i)for(unsigned offset=0;offset<8;++offset){
        unsigned v=((1u<<i)-1)<<offset;
        const uint8_t bytes[]{uint8_t(v),uint8_t(v>>8)};
        Bits bits{bytes,offset};
        check(code.huff(bits)==i&&bits.pos==offset+std::min(9u,i+1));
    }
    const uint8_t last[]{0xff};
    Bits bits{last};
    try{code.huff(bits);}catch(const std::runtime_error&){return;}
    throw std::logic_error("truncated prefix read beyond input");
}
}
int main()try{
    for(bool serial:{true,false}){
        cpv::ScopedDecodePolicy policy({serial,serial});
        modes();nested();deepLayers();prefix();
    }
    std::cout<<"JPEG XL masked patches, nested XYB slots and prefix tails passed\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
