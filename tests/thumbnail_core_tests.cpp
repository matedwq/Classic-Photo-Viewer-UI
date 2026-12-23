#include "decode_policy.hpp"
#include "thumbnail_core.hpp"
#include <algorithm>
#include <array>
#include <cstdint>
#include <iostream>
#include <limits>
#include <string>

namespace {
unsigned checks=0;
void check(bool ok,const char* label){++checks;if(!ok)throw std::runtime_error(label);}
template<class F> void rejects(F&& f,cpv::ThumbnailFailure reason,const char* label){
    bool caught=false;try{f();}catch(const cpv::ThumbnailError& e){caught=e.reason()==reason;}
    check(caught,label);
}
cpv::Image labels(){
    cpv::Image im{2,3,std::vector<std::uint8_t>(24)};
    for(unsigned i=0;i<6;++i){im.pixels[i*4]=static_cast<std::uint8_t>(i+1);im.pixels[i*4+3]=255;}
    return im;
}
struct Stream final:cpv::ThumbnailInputStream {
    std::vector<std::uint8_t> data;std::uint64_t advertised{};std::size_t position{},part=65536;
    unsigned reads{},rewinds{};bool known=true,no_progress{},lying_count{};
    explicit Stream(std::initializer_list<std::uint8_t> bytes):data(bytes),advertised(data.size()){}
    bool length(std::uint64_t& bytes) override{bytes=advertised;return known;}
    void rewind() override{++rewinds;position=0;}
    cpv::ThumbnailReadResult read(std::span<std::uint8_t> out) override{
        ++reads;
        if(no_progress)return {0,false};
        if(lying_count)return {out.size()+1,false};
        const auto n=std::min({out.size(),part,data.size()-position});
        std::copy_n(data.begin()+static_cast<std::ptrdiff_t>(position),n,out.begin());position+=n;
        return {n,position==data.size()};
    }
};
struct Cancel {unsigned calls{},at{};};
bool cancelled(void* v) noexcept{auto& c=*static_cast<Cancel*>(v);return ++c.calls>=c.at;}
void geometry(){
    auto a=cpv::thumbnail_size(4000,3000,256);check(a.width==256&&a.height==192,"4:3 aspect");
    a=cpv::thumbnail_size(63,47,1024);check(a.width==63&&a.height==47,"no upscale");
    a=cpv::thumbnail_size(1,65536,1);check(a.width==1&&a.height==1,"thin portrait rounds safely");
    a=cpv::thumbnail_size(4000,3000,0xffffffffu);check(a.width==1024&&a.height==768,"large request bounded");
    rejects([]{cpv::thumbnail_size(0,1,1);},cpv::ThumbnailFailure::invalid,"zero source");
    rejects([]{cpv::thumbnail_size(1,1,0);},cpv::ThumbnailFailure::invalid,"zero request");
    rejects([]{cpv::thumbnail_size(0xffffffffu,0xffffffffu,1);},cpv::ThumbnailFailure::budget,"hostile products");
    rejects([]{cpv::thumbnail_size(8192,8192,256);},cpv::ThumbnailFailure::budget,"source pixel admission");
    auto l=cpv::ThumbnailLimits{};l.output_edge=1025;
    rejects([&]{cpv::thumbnail_size(1,1,1,l);},cpv::ThumbnailFailure::budget,"output configuration bounded");
}
void orientation(){
    const auto im=labels();const auto original=im.pixels;
    constexpr std::array<std::array<unsigned,6>,8> expected{{
        {{1,2,3,4,5,6}},{{2,1,4,3,6,5}},{{6,5,4,3,2,1}},{{5,6,3,4,1,2}},
        {{1,3,5,2,4,6}},{{5,3,1,6,4,2}},{{6,4,2,5,3,1}},{{2,4,6,1,3,5}}
    }};
    for(unsigned o=1;o<=8;++o){
        const auto t=cpv::make_thumbnail(im,16,o);
        check(t.width==(o>=5?3u:2u)&&t.height==(o>=5?2u:3u),"orientation geometry");
        check(!t.has_alpha,"orientation stays opaque");
        for(unsigned p=0;p<6;++p){check(t.pixels[4*p]==expected[o-1][p],"independent 2x3 orientation map");check(t.pixels[4*p+3]==255,"orientation alpha");}
    }
    check(im.pixels==original,"orientation never mutates source");
    rejects([&]{cpv::make_thumbnail(im,2,0);},cpv::ThumbnailFailure::invalid,"orientation zero");
    rejects([&]{cpv::make_thumbnail(im,2,9);},cpv::ThumbnailFailure::invalid,"orientation nine");
}
void largeRows(){
    cpv::Image im{2051,117,std::vector<std::uint8_t>(2051*117*4)};
    for(bool alpha:{false,true}){
        for(unsigned i=0;i<im.pixels.size();++i)
            im.pixels[i]=(i%4==3&&!alpha)?255:std::uint8_t(i*67+i/23);
        for(unsigned edge:{1u,3u,17u,63u,96u,127u,256u,1024u})for(unsigned orientation:{1u,5u,6u,8u}){
            auto native=cpv::make_thumbnail(im,edge,orientation);
            cpv::ScopedDecodePolicy scalar({true,true});
            auto reference=cpv::make_thumbnail(im,edge,orientation);
            check(native.width==reference.width&&native.height==reference.height&&
                  native.has_alpha==reference.has_alpha&&native.pixels==reference.pixels,"large row integration");
        }
    }
}
void filtering(){
    for(unsigned w:{1u,7u,17u,79u,513u})for(unsigned h:{1u,13u,57u,256u}){
        cpv::Image im{w,h,std::vector<std::uint8_t>(w*h*4)};
        for(unsigned i=0;i<w*h;++i){
            for(unsigned c=0;c<3;++c)im.pixels[4*i+c]=std::uint8_t((i*157+c*7)%256);
            im.pixels[4*i+3]=255;
        }
        auto flipped=im;
        for(unsigned y=0;y<h;++y)for(unsigned x=0;x<w;++x)
            std::copy_n(im.pixels.data()+4*(y*w+x),4,flipped.pixels.data()+4*(y*w+w-1-x));
        for(auto edge:{1u,3u,8u,32u,127u,256u,1024u}){
            auto scalar=cpv::make_thumbnail(flipped,edge,2);
            auto copy=im;
            auto fast=cpv::finish_thumbnail(std::move(copy),edge,1,{},{});
            check(fast.pixels==scalar.pixels&&!fast.has_alpha,"opaque area filter scalar parity");
        }
        for(unsigned i=0;i<std::min(w*h,33u);++i){
            im.pixels[4*i+3]=254;
            check(cpv::has_transparency(im),"SSE2 alpha lane and tail");
            im.pixels[4*i+3]=255;
        }
    }
    cpv::Image a{3,1,{0,0,0,255,255,0,0,255,0,0,0,255}};
    auto t=cpv::make_thumbnail(a,2);
    check(t.width==2&&t.height==1,"fractional area geometry");
    check(t.pixels==std::vector<std::uint8_t>({85,0,0,255,85,0,0,255}),"independent 3-to-2 exact area average");
    cpv::Image b{2,1,{0,0,255,255,255,0,0,0}};
    t=cpv::make_thumbnail(b,1);
    check(t.has_alpha&&t.pixels==std::vector<std::uint8_t>({0,0,128,128}),"transparent blue contributes no fringe");
    cpv::Image c{1,1,{200,100,50,128}};t=cpv::make_thumbnail(c,1);
    check(t.pixels==std::vector<std::uint8_t>({100,50,25,128}),"premultiply once with nearest rounding");
    c.pixels={255,255,255,0};t=cpv::make_thumbnail(c,1);
    check(t.pixels==std::vector<std::uint8_t>({0,0,0,0}),"zero alpha clears hidden colors");
    cpv::Image d{4,4,std::vector<std::uint8_t>(64)};
    for(unsigned y=0;y<4;++y)for(unsigned x=0;x<4;++x){const auto p=(y*4+x)*4;d.pixels[p]=static_cast<std::uint8_t>(10*(y*4+x));d.pixels[p+3]=255;}
    t=cpv::make_thumbnail(d,2);
    check(t.pixels==std::vector<std::uint8_t>({25,0,0,255,45,0,0,255,105,0,0,255,125,0,0,255}),"independent 2x2 block means");
    for(unsigned alpha=0;alpha<=255;++alpha){
        c.pixels={255,127,1,static_cast<std::uint8_t>(alpha)};t=cpv::make_thumbnail(c,1);
        check(t.pixels[0]==alpha&&t.pixels[1]<=alpha&&t.pixels[2]<=alpha&&t.pixels[3]==alpha,"all alpha levels remain premultiplied");
    }
    auto l=cpv::ThumbnailLimits{};l.resize_taps=5;
    rejects([&]{cpv::make_thumbnail(d,2,1,l);},cpv::ThumbnailFailure::budget,"resize work rejected before pixels");
    d.pixels.pop_back();rejects([&]{cpv::make_thumbnail(d,2);},cpv::ThumbnailFailure::invalid,"short source raster");
    auto source=labels();Cancel cancel{0,3};
    rejects([&]{cpv::make_thumbnail(source,3,1,{}, {cancelled,&cancel});},cpv::ThumbnailFailure::cancelled,"cancel at row checkpoint");
    check(source.pixels==labels().pixels,"cancel never mutates source");
}
void streams(){
    Stream s{1,2,3,4};s.position=2;s.part=1;
    check(cpv::read_thumbnail_input(s)==s.data&&s.rewinds==1&&s.reads==4,"short reads and rewind");
    s=Stream{1,2,3};s.known=false;s.part=2;check(cpv::read_thumbnail_input(s)==s.data,"unknown stream length");
    s=Stream{};check(cpv::read_thumbnail_input(s).empty(),"empty snapshot permitted for decoder rejection");
    s=Stream{1};s.advertised=std::numeric_limits<std::uint64_t>::max();
    rejects([&]{cpv::read_thumbnail_input(s);},cpv::ThumbnailFailure::budget,"huge advertised stream");
    check(s.rewinds==0&&s.reads==0,"oversized input not read");
    s=Stream{};s.data.resize(128);s.advertised=80ULL*1024*1024;
    rejects([&]{cpv::read_thumbnail_input(s);},cpv::ThumbnailFailure::budget,"oversized non-camera stream");
    check(s.position==16,"signature only");
    s.data[0]=s.data[1]='I';s.data[2]=42;s.part=7;
    rejects([&]{cpv::read_thumbnail_input(s);},cpv::ThumbnailFailure::stream,"truncated oversized TIFF header");
    auto nested=cpv::ThumbnailLimits{};nested.input_bytes=4*1024*1024;
    s.position=0;
    rejects([&]{cpv::read_thumbnail_input(s,nested);},cpv::ThumbnailFailure::budget,"nested stream limit");
    check(s.position==0,"nested oversized stream not read");
    s=Stream{1,2};s.advertised=1;
    rejects([&]{cpv::read_thumbnail_input(s);},cpv::ThumbnailFailure::stream,"understated size detects extra bytes");
    s=Stream{1};s.advertised=2;
    rejects([&]{cpv::read_thumbnail_input(s);},cpv::ThumbnailFailure::stream,"truncated advertised stream");
    s=Stream{1};s.no_progress=true;
    rejects([&]{cpv::read_thumbnail_input(s);},cpv::ThumbnailFailure::stream,"no-progress stream");
    s=Stream{1};s.lying_count=true;
    rejects([&]{cpv::read_thumbnail_input(s);},cpv::ThumbnailFailure::stream,"lying stream count");
    auto limits=cpv::ThumbnailLimits{};limits.input_bytes=2;s=Stream{1,2,3};s.known=false;
    rejects([&]{cpv::read_thumbnail_input(s,limits);},cpv::ThumbnailFailure::budget,"unknown stream hard byte bound");
    s=Stream{1,2};s.known=false;check(cpv::read_thumbnail_input(s,limits)==s.data,"exact input limit");
    s=Stream{1,2,3};Cancel cancel{0,1};
    rejects([&]{cpv::read_thumbnail_input(s,{}, {cancelled,&cancel});},cpv::ThumbnailFailure::cancelled,"cancel before source read");
    check(s.reads==0&&s.rewinds==0,"cancel preserves untouched stream");
}
}
int main(){try{geometry();orientation();filtering();largeRows();streams();std::cout<<"thumbnail core: "<<checks<<" checks PASS\n";return 0;}catch(const std::exception& e){std::cerr<<"thumbnail core FAIL: "<<e.what()<<'\n';return 1;}}
