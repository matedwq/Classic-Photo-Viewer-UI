#include "avif_transform.hpp"
#include "avif_container.hpp"
#include <algorithm>
#include <array>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>
namespace {
using namespace cpv;
unsigned raster_cases=0,geometry_cases=0,malformed_checks=0,unsupported_checks=0;
void require(bool condition,const char* message){
    if(!condition)throw std::runtime_error(message);
}
std::array<std::uint8_t,4> pixel(unsigned id){
    return {static_cast<std::uint8_t>(id),static_cast<std::uint8_t>(17*id+3),
        static_cast<std::uint8_t>(251-7*id),static_cast<std::uint8_t>((id-1)*31)};
}
Image image(unsigned width,unsigned height){
    Image out{width,height,{}};
    out.pixels.reserve(std::size_t(width)*height*4);
    for(unsigned i=0;i<width*height;++i){
        const auto value=pixel(i+1);out.pixels.insert(out.pixels.end(),value.begin(),value.end());
    }
    return out;
}
void expect(const Image& input,const std::vector<HeifValue>& transforms,
    unsigned width,unsigned height,const std::vector<unsigned>& ids){
    const auto size=validate_avif_transforms(input.width,input.height,transforms);
    require(size.width==width&&size.height==height,"preflight dimensions");
    const auto out=apply_avif_transforms(input,transforms);
    require(out.width==width&&out.height==height&&ids.size()==std::size_t(width)*height&&
        out.pixels.size()==ids.size()*4,"raster dimensions");
    for(std::size_t i=0;i<ids.size();++i){
        const auto value=pixel(ids[i]);
        for(unsigned c=0;c<4;++c)require(out.pixels[4*i+c]==value[c],"BGRA pixel mapping");
    }
    ++raster_cases;
}
void geometry(unsigned width,unsigned height,const std::vector<HeifValue>& transforms,
    unsigned final_width,unsigned final_height){
    const auto out=validate_avif_transforms(width,height,transforms);
    require(out.width==final_width&&out.height==final_height,"geometry-only result");
    ++geometry_cases;
}
template<class F> void invalid(F&& action){
    try{action();}
    catch(const AvifUnsupported& error){throw std::runtime_error("malformed check "+
        std::to_string(malformed_checks+1)+" classified as unsupported: "+error.what());}
    catch(const std::runtime_error&){++malformed_checks;return;}
    throw std::runtime_error("malformed check "+std::to_string(malformed_checks+1)+" accepted");
}
template<class F> void deferred(F&& action){
    try{action();}
    catch(const AvifUnsupported&){++unsupported_checks;return;}
    catch(const std::runtime_error& error){throw std::runtime_error("unsupported check "+
        std::to_string(unsupported_checks+1)+" classified as malformed: "+error.what());}
    throw std::runtime_error("unsupported check "+std::to_string(unsupported_checks+1)+" accepted");
}
void invalid_properties(const Image& input,const std::vector<HeifValue>& transforms){
    invalid([&]{(void)validate_avif_transforms(input.width,input.height,transforms);});
    invalid([&]{(void)apply_avif_transforms(input,transforms);});
}
void deferred_properties(const Image& input,const std::vector<HeifValue>& transforms){
    deferred([&]{(void)validate_avif_transforms(input.width,input.height,transforms);});
    deferred([&]{(void)apply_avif_transforms(input,transforms);});
}
// Independent expected coordinates are gathered in output order. Production
// rotates by scattering input pixels; these inverse maps also check nonsquare
// dimensions. Fixed literal anchors below independently disambiguate direction
// and the encoded mirror axis, including their noncommutative compositions.
std::vector<unsigned> orientation_ids(unsigned width,unsigned height,unsigned turns,
    unsigned axis,bool mirror_first){
    const unsigned ow=(turns&1)?height:width,oh=(turns&1)?width:height;
    std::vector<unsigned> ids;
    for(unsigned y=0;y<oh;++y)for(unsigned x=0;x<ow;++x){
        unsigned dx=x,dy=y;
        if(!mirror_first){if(axis)dx=ow-1-dx;else dy=oh-1-dy;}
        unsigned sx=0,sy=0;
        switch(turns){
        case 0:sx=dx;sy=dy;break;
        case 1:sx=width-1-dy;sy=dx;break;
        case 2:sx=width-1-dx;sy=height-1-dy;break;
        case 3:sx=dy;sy=height-1-dx;break;
        default:throw std::runtime_error("test rotation");
        }
        if(mirror_first){if(axis)sx=width-1-sx;else sy=height-1-sy;}
        ids.push_back(sy*width+sx+1);
    }
    return ids;
}
} // namespace
int main(){try{
    using namespace cpv;
    constexpr auto umax=std::numeric_limits<std::uint32_t>::max();
    constexpr auto imin=std::numeric_limits<std::int32_t>::min();
    constexpr auto imax=std::numeric_limits<std::int32_t>::max();
    const auto p=image(3,2),q=image(4,3);
    expect(p,{},3,2,{1,2,3,4,5,6});
    expect(p,{HeifRotation{0}},3,2,{1,2,3,4,5,6});
    expect(p,{HeifRotation{1}},2,3,{3,6,2,5,1,4});
    expect(p,{HeifRotation{2}},3,2,{6,5,4,3,2,1});
    expect(p,{HeifRotation{3}},2,3,{4,1,5,2,6,3});
    expect(p,{HeifMirror{0}},3,2,{4,5,6,1,2,3});
    expect(p,{HeifMirror{1}},3,2,{3,2,1,6,5,4});
    expect(p,{HeifRotation{1},HeifMirror{0}},2,3,{1,4,2,5,3,6});
    expect(p,{HeifMirror{0},HeifRotation{1}},2,3,{6,3,5,2,4,1});
    expect(q,{HeifAperture{4,1,3,1,0,1,0,1}},4,3,{1,2,3,4,5,6,7,8,9,10,11,12});
    expect(q,{HeifAperture{2,1,2,1,-1,1,-1,2}},2,2,{1,2,5,6});
    expect(q,{HeifAperture{2,1,2,1,1,1,1,2}},2,2,{7,8,11,12});
    expect(q,{HeifAperture{6,3,4,4,0,1,0,1}},2,1,{6,7});
    expect(q,{HeifRotation{1},HeifAperture{2,1,2,1,1,2,1,1}},2,2,{6,10,5,9});
    expect(q,{HeifAperture{2,1,3,1,0,1,0,1},HeifRotation{1},HeifMirror{1}},3,2,{11,7,3,10,6,2});
    for(auto spacing:{1u,3u,umax})expect(p,{HeifAspect{spacing,spacing}},3,2,{1,2,3,4,5,6});
    expect(q,{HeifAperture{2,1,3,1,0,1,0,1},HeifAspect{3,3},HeifRotation{1},HeifMirror{1}},
        3,2,{11,7,3,10,6,2});
    expect(p,{HeifAperture{2,1,1,1,imax,umax-1,imax,umax-1}},2,1,{5,6});
    expect(q,{HeifAperture{2,1,3,1,imin,0x80000000u,0,umax}},2,3,{1,2,5,6,9,10});
    expect(p,{HeifAperture{umax,umax,umax,umax,0,umax,1,2}},1,1,{5});
    require(raster_cases==22,"literal raster anchor count");

    unsigned crops=0,orientations=0;
    for(unsigned width=1;width<=5;++width)for(unsigned height=1;height<=5;++height){
        const auto input=image(width,height);
        for(unsigned cw=1;cw<=width;++cw)for(unsigned ch=1;ch<=height;++ch)
            for(unsigned y=0;y<=height-ch;++y)for(unsigned x=0;x<=width-cw;++x){
                // Encode an independently selected integer rectangle as clap.
                HeifAperture aperture{cw,1,ch,1,
                    static_cast<std::int32_t>(2*x+cw)-static_cast<std::int32_t>(width),2,
                    static_cast<std::int32_t>(2*y+ch)-static_cast<std::int32_t>(height),2};
                std::vector<unsigned> ids;
                for(unsigned row=y;row<y+ch;++row)for(unsigned col=x;col<x+cw;++col)
                    ids.push_back(row*width+col+1);
                expect(input,{aperture},cw,ch,ids);++crops;
            }
        for(unsigned turns=0;turns<4;++turns)for(unsigned axis=0;axis<2;++axis)
            for(bool mirror_first:{false,true}){
                std::vector<HeifValue> transforms{HeifRotation{static_cast<std::uint8_t>(turns)},
                    HeifMirror{static_cast<std::uint8_t>(axis)}};
                if(mirror_first)std::reverse(transforms.begin(),transforms.end());
                expect(input,transforms,(turns&1)?height:width,(turns&1)?width:height,
                    orientation_ids(width,height,turns,axis,mirror_first));
                ++orientations;
            }
    }
    require(crops==1225&&orientations==400,"exhaustive raster coverage");

    geometry(8192,8192,{},8192,8192); // Exact 256 MiB bound, no allocation.
    geometry(65536,1024,{},65536,1024);
    geometry(65536,1024,{HeifRotation{0},HeifAspect{umax,umax}},65536,1024);
    geometry(30000,1,{HeifRotation{1}},1,30000);
    geometry(30000,2236,{HeifMirror{0}},30000,2236);
    auto long_row=image(65536,1);
    const auto identity=apply_avif_transforms(long_row,std::vector<HeifValue>{HeifAspect{1,1},HeifRotation{0}});
    require(identity.width==long_row.width&&identity.height==long_row.height&&identity.pixels==long_row.pixels,
        "large no-op input retains AV1 dimensions");++raster_cases;
    const auto boundary=image(30000,1);
    std::vector<unsigned> boundary_ids;
    for(unsigned i=30000;i>0;--i)boundary_ids.push_back(i);
    expect(boundary,{HeifRotation{1}},1,30000,boundary_ids);

    invalid_properties(p,{HeifRotation{4}});
    invalid_properties(p,{HeifRotation{255}});
    invalid_properties(p,{HeifMirror{2}});
    invalid_properties(p,{HeifMirror{255}});
    invalid_properties(p,{HeifAspect{0,1}});
    invalid_properties(p,{HeifAspect{1,0}});
    invalid_properties(p,{std::monostate{}});
    invalid_properties(p,{HeifSpatial{3,2}});
    invalid_properties(p,{HeifColor{}});
    invalid_properties(p,{HeifRotation{0},HeifRotation{1}});
    invalid_properties(p,{HeifMirror{0},HeifMirror{1}});
    invalid_properties(p,{HeifAspect{1,1},HeifAspect{3,3}});
    const HeifAperture full{3,1,2,1,0,1,0,1};
    invalid_properties(p,{full,full});
    invalid_properties(p,std::vector<HeifValue>(5,HeifRotation{0}));
    for(unsigned field=0;field<6;++field){
        auto aperture=full;
        switch(field){
        case 0:aperture.width_n=0;break;
        case 1:aperture.width_d=0;break;
        case 2:aperture.height_n=0;break;
        case 3:aperture.height_d=0;break;
        case 4:aperture.horizontal_d=0;break;
        case 5:aperture.vertical_d=0;break;
        }
        invalid_properties(p,{aperture});
    }
    invalid_properties(p,{HeifAperture{4,1,2,1,0,1,0,1}});
    invalid_properties(p,{HeifAperture{3,1,3,1,0,1,0,1}});
    invalid_properties(p,{HeifAperture{2,1,1,1,-1,1,0,2}});
    invalid_properties(p,{HeifAperture{2,1,1,1,1,1,0,2}});
    invalid_properties(p,{HeifAperture{2,1,1,1,-1,2,-1,1}});
    invalid_properties(p,{HeifAperture{2,1,1,1,-1,2,1,1}});
    invalid_properties(p,{HeifAperture{umax,1,1,1,0,1,0,1}});
    invalid_properties(p,{HeifAperture{1,1,1,1,imin,1,0,1}});
    invalid_properties(p,{HeifAperture{1,1,1,1,imax,1,0,1}});
    invalid_properties(p,{HeifAperture{2,1,1,1,imin,umax,0,1}});
    invalid_properties(p,{HeifRotation{1},HeifAperture{3,1,1,1,0,1,0,1}});
    deferred_properties(p,{HeifAspect{2,1}});
    deferred_properties(p,{HeifAperture{3,2,1,1,0,1,0,1}});
    deferred_properties(p,{HeifAperture{1,1,3,2,0,1,0,1}});
    deferred_properties(p,{HeifAperture{2,1,1,1,0,1,0,1}});
    deferred_properties(p,{HeifAperture{1,1,1,1,0,1,0,1}});
    deferred_properties(p,{HeifAperture{2,1,1,1,imax,umax,1,2}});
    deferred_properties(p,{HeifAperture{1,1,1,1,imin,umax,1,2}});
    deferred_properties(p,{HeifAperture{umax,umax-1,1,1,0,1,0,1}});
    deferred_properties(q,{HeifAperture{2,1,2,1,1,2,1,2},HeifRotation{1}});
    invalid([&]{(void)validate_avif_transforms(0,1,{});});
    invalid([&]{(void)validate_avif_transforms(1,0,{});});
    deferred([&]{(void)validate_avif_transforms(65537,1,{});});
    deferred([&]{(void)validate_avif_transforms(1,65537,{});});
    deferred([&]{(void)validate_avif_transforms(65536,1025,{});});
    deferred([&]{(void)validate_avif_transforms(30000,2237,{});});
    deferred([&]{(void)validate_avif_transforms(umax,umax,{});});
    deferred([&]{(void)validate_avif_transforms(30001,1,std::vector<HeifValue>{HeifRotation{1}});});
    deferred([&]{(void)validate_avif_transforms(1,30001,std::vector<HeifValue>{HeifMirror{0}});});
    deferred([&]{(void)validate_avif_transforms(30001,1,
        std::vector<HeifValue>{HeifAperture{30000,1,1,1,-1,2,0,1}});});
    invalid([&]{(void)apply_avif_transforms(Image{},{});});
    invalid([&]{(void)apply_avif_transforms(Image{3,2,{}},{});});
    invalid([&]{auto short_image=p;short_image.pixels.pop_back();
        (void)apply_avif_transforms(std::move(short_image),std::vector<HeifValue>{HeifRotation{0}});});
    invalid([&]{auto long_image=p;long_image.pixels.push_back(0);
        (void)apply_avif_transforms(std::move(long_image),std::vector<HeifValue>{HeifAspect{1,1}});});
    deferred([&]{(void)apply_avif_transforms(Image{umax,umax,{}},{});});

    std::cout<<"AVIF transforms "<<raster_cases<<" exact BGRA rasters / "<<geometry_cases
        <<" allocation-free geometry checks / "<<malformed_checks<<" malformed / "
        <<unsupported_checks<<" unsupported rejection checks PASS\n";
    return raster_cases==1649&&geometry_cases==5&&malformed_checks==68&&unsupported_checks==27?0:1;
}catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}}
