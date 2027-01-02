#include "avc.hpp"
#include "vvc.hpp"
#include "scene.hpp"
#include "extra_formats.hpp"
#include "j2k.hpp"
#include "jxr.hpp"
#include "professional.hpp"
#include "dng.hpp"
#include "cr2.hpp"
#include "camera_raw.hpp"
#include "jxl.hpp"
#include "image_decode.hpp"
#include "jpeg.hpp"
#include "heif_icc.hpp"
#include "tiff.hpp"
#include "scientific.hpp"
#include "png.hpp"
#include "gif_playback.hpp"
#include "webp_playback.hpp"
#include "heif_alpha.hpp"
#include "heif_playback.hpp"
#include "avif_raster.hpp"
#include "bmff.hpp"
#include <array>
#include <algorithm>
#include <stdexcept>
namespace cpv {
bool has_gif_signature(std::span<const std::uint8_t> b) noexcept{
    return b.size()>=6&&b[0]=='G'&&b[1]=='I'&&b[2]=='F'&&b[3]=='8'&&
           (b[4]=='7'||b[4]=='9')&&b[5]=='a';
}
static Image decode_impl(std::span<const std::uint8_t>,bool*,bool* = nullptr,bool* = nullptr);
Image decode_image(std::span<const std::uint8_t> b){return decode_impl(b,nullptr);}
Image decode_for_viewer(std::span<const std::uint8_t> b,bool& camera_preview,bool* heif_base,bool* incomplete,bool* saved_composite){
    if(saved_composite)*saved_composite=false;
    if(heif_base)*heif_base=false;
    camera_preview=false;
    if(incomplete)*incomplete=false;
    if(jxr_signature(b)){
        bool partial=false;
        Image image;
        read_jxr(b,&image,&partial);
        if(incomplete)*incomplete=partial;
        return image;
    }
    if(has_j2k_signature(b)&&!alternative_raster(b)){
        bool partial=false;
        auto image=decode_j2k(b,0,&partial);
        if(incomplete)*incomplete=partial;
        return image;
    }
    if(b.size()>=2&&b[0]=='B'&&(b[1]=='M'||b[1]=='A')){
        bool partial=false;
        auto out=decode_bmp_for_display(b,partial);
        if(incomplete)*incomplete=partial;
        return out;
    }
    if(has_gif_signature(b)){
        bool partial=false;
        GifPlayback p(decode_gif_for_display(b,partial));
        if(incomplete)*incomplete=partial;
        return p.image();
    }
    if(has_webp_signature(b)){
        const auto c=parse_webp_for_display(b,true);
        if(!c.animated){
            bool partial=false;
            auto image=decode_webp_still_for_display(b,c.frames.front(),partial);
            if(incomplete)*incomplete=partial;
            return image;
        }
        auto animation=prepare_webp_playback(b);
        if(incomplete)*incomplete=animation.partial;
        WebpPlayback p(std::move(animation));return p.image();
    }
    if(b.size()>=4&&((b[0]=='I'&&b[1]=='I'&&(b[2]==42||b[2]==43)&&b[3]==0)||
        (b[0]=='M'&&b[1]=='M'&&b[2]==0&&(b[3]==42||b[3]==43)))&&
        !science::signature(b)&&!has_cr2_signature(b)&&camera_signature(b).empty()&&!has_dng_signature(b)){
        const auto page=tiff_pages(b,true).front();
        if(std::uint64_t(page.full.width)*page.full.height>64ull*1024*1024)
            return tiff_overview(b,page);
        try{return decode_tiff(b);}
        catch(const std::runtime_error&){
            auto image=recover_tiff_rows(b,page.full.offset);
            if(incomplete)*incomplete=true;
            return image;
        }
    }
    bool partial=false;
    try{return decode_impl(b,heif_base,saved_composite,incomplete?incomplete:&partial);}
    catch(const std::runtime_error&){
        if(camera_signature(b).empty()&&!has_cr2_signature(b)&&!has_dng_signature(b))throw;
        auto d=embedded_camera_info(b);
        // A tiny EXIF icon is not suitable for viewing.
        if(std::max(d.width,d.height)<640||std::min(d.width,d.height)<240)throw;
        // Large in-camera JPEGs can exceed the combined plane + BGRA
        // budget. Use the validated reduced IDCT only in this labelled path.
        unsigned scale=1;
        Image image;
        try{image=decode_jpeg(d.preview);}
        catch(const std::runtime_error&){
            if(std::uint64_t(d.width)*d.height<32u*1024*1024)throw;
            scale=2;
            image=decode_jpeg_reduced(d.preview,scale);
        }
        d.width=(d.width+scale-1)/scale;d.height=(d.height+scale-1)/scale;
        if(image.width!=d.width||image.height!=d.height)throw;
        camera_preview=true;
        const auto o=d.orientation;
        if(o==1)return image;
        Image out{d.width,d.height,std::vector<std::uint8_t>(image.pixels.size())};
        if(o>=5)std::swap(out.width,out.height);
        for(unsigned y=0;y<d.height;++y)for(unsigned x=0;x<d.width;++x){
            unsigned u=(o==2||o==3||o==7||o==8)?d.width-1-x:x;
            unsigned v=(o==3||o==4||o==6||o==7)?d.height-1-y:y;
            if(o>=5)std::swap(u,v);
            std::copy_n(image.pixels.data()+4*(std::size_t(y)*d.width+x),4,
                        out.pixels.data()+4*(std::size_t(v)*out.width+u));
        }
        return out;
    }
}
static Image decode_impl(std::span<const std::uint8_t> b,bool* heif_base,bool* saved_composite,bool* incomplete){
    if(alternative_raster(b))return decode_extra(b);
    if(science::nd_stack(b))return science::parse(TiffInput(b)).draw(0,0);
    if(has_j2k_signature(b))return decode_j2k(b);
    if(has_jxl_signature(b))return decode_jxl(b);
    if(b.size()>=2){
        if(b[0]=='B'&&(b[1]=='M'||b[1]=='A'))return decode_bmp(b);
        if(b[0]==0xff&&b[1]==0xd8){
            if(!camera_signature(b).empty())return decode_camera(b);
            auto image=decode_jpeg(b);
            manage_jpeg(image,b);
            return image;
        }
    }
    if(science::signature(b))return decode_extra(b);
    if(has_cr2_signature(b))return decode_cr2(b);
    if(!camera_signature(b).empty())return decode_camera(b);
    if(b.size()>=4&&
       ((b[0]=='I'&&b[1]=='I'&&(b[2]==42||b[2]==43)&&b[3]==0)||
        (b[0]=='M'&&b[1]=='M'&&b[2]==0&&(b[3]==42||b[3]==43))))
        return has_dng_signature(b)?decode_dng(b):decode_tiff(b);
    constexpr std::array<std::uint8_t,8> png{137,80,78,71,13,10,26,10};
    if(b.size()>=png.size()&&std::equal(png.begin(),png.end(),b.begin()))return decode_png(b);
    if(has_gif_signature(b)){GifPlayback p(decode_gif(b));return p.image();}
    if(has_webp_signature(b)){
        const auto c=parse_webp_for_display(b);
        if(c.animated){WebpPlayback p(prepare_webp_playback(b));return p.image();}
        return decode_webp_frame(b,c.frames.front());
    }
    // BMFF dispatch is deliberately restricted to a first ftyp box. The
    // full bounded parser, not a filename or an unchecked major brand,
    // validates all brands and sizes before admitting a still HEIF/AVIF image.
    if(b.size()>=8&&b[4]=='f'&&b[5]=='t'&&b[6]=='y'&&b[7]=='p'){
        b=first_avif_file(b);
        const auto container=parse_bmff(b);
        if(container.sequence_brand&&!container.av1_brand){
            if(heif_timed(container)){
                if(!container.meta)return heif_poster(b,64u*1024*1024,6);
            }else if(container.major_brand!=fourcc('m','i','f','1'))
                throw std::runtime_error("Unsupported HEIF/BMFF codec or sequence");
        }
        if(container.av1_brand)return decode_avif_for_display(b,heif_base,3,nullptr,incomplete);
        if(container.vvc_brand&&!container.hevc_brand&&!container.avc_brand)return decode_vvic(b,64u*1024*1024,3);
        if(container.avc_brand)return decode_avci(b,64u*1024*1024,3);
        if(!container.heif_brand)
            throw std::runtime_error("Unsupported HEIF/BMFF codec or sequence");
        return decode_heif_image_primary(b,heif_base);
    }
    if(scene_signature(b))return decode_extra(b);
    if(!extra_info(b).format.empty())return decode_extra(b);
    if(professional_signature(b))return decode_professional(b,0,saved_composite);
    throw std::runtime_error("Unsupported image signature");
}
}
