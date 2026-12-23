#pragma once
#include "viewer_playback.hpp"
#include "avif_raster.hpp"
#include "camera_raw.hpp"
#include "cr2.hpp"
#include "dng.hpp"
#include "image_decode.hpp"
#include "jpeg.hpp"
#include "jxr.hpp"
#include "png.hpp"
#include "professional.hpp"
#include "scientific_pair.hpp"
#include "tiff.hpp"
#include "format_registry.hpp"
#include "thumbnail_admission.hpp"
#include "thumbnail_decode.hpp"
#include <filesystem>
#include <fstream>

namespace cpv::mac {
namespace fs=std::filesystem;
using Bytes=std::vector<std::uint8_t>;
inline Bytes read_file(const fs::path& path){
    if(!fs::is_regular_file(path))throw std::runtime_error("Expected a local file");
    const auto n=fs::file_size(path);
    if(!n||n>256ull*1024*1024)throw std::runtime_error("File outside the viewer input limit");
    Bytes data(n);
    std::ifstream input(path,std::ios::binary);
    if(!input.read(reinterpret_cast<char*>(data.data()),n)||input.peek()!=EOF)
        throw std::runtime_error("File changed or unavailable");
    return data;
}
class Stream final: public ThumbnailInputStream {
    std::ifstream input;
    std::uint64_t size;
public:
    explicit Stream(const fs::path& file):input(file,std::ios::binary),size(fs::file_size(file)){
        if(!input)throw std::runtime_error("Thumbnail input unavailable");
    }
    bool length(std::uint64_t& n)override{n=size;return true;}
    bool seek(std::uint64_t offset)override{
        if(offset>size)return false;
        input.clear();return bool(input.seekg(offset));
    }
    void rewind()override{if(!seek(0))throw std::runtime_error("Cannot rewind");}
    ThumbnailReadResult read(std::span<std::uint8_t> dst)override{
        input.read(reinterpret_cast<char*>(dst.data()),dst.size());
        if(input.bad())throw std::runtime_error("Thumbnail read failed");
        return {std::size_t(input.gcount()),input.eof()};
    }
};
inline ThumbnailBitmap thumbnail(const fs::path& file,unsigned edge){
    static ThumbnailAdmission admission;
    if(!fs::is_regular_file(file))throw std::runtime_error("Invalid thumbnail request");
    Stream stream(file);
    return decode_thumbnail_stream(stream,edge,{},{},&admission).bitmap;
}
inline bool supported(const fs::path& path){
    auto ext=path.extension().string();
    if(ext.size()>32||std::any_of(ext.begin(),ext.end(),[](unsigned char c){return c>=128;}))return false;
    return registered_extension(std::wstring(ext.begin(),ext.end()));
}
inline fs::path adjacent(const fs::path& file,int delta){
    std::vector<fs::path> files;
    std::error_code ec;
    for(auto& entry:fs::directory_iterator(file.parent_path(),fs::directory_options::skip_permission_denied)){
        if(supported(entry.path())&&entry.is_regular_file(ec))files.push_back(entry.path());
    }
    if(files.empty())return file;
    std::sort(files.begin(),files.end());
    auto i=std::lower_bound(files.begin(),files.end(),file);
    if(delta>0){
        if(i!=files.end()&&*i==file)++i;
        return i==files.end()?files.front():*i;
    }
    return i==files.begin()?files.back():*std::prev(i);
}

// Owned by the serial decode queue. The UI receives immutable display buffers.
struct Media {
    fs::path path;
    Image still;
    std::vector<float> linear;
    std::unique_ptr<ViewerPlayback> animation;
    std::unique_ptr<ScenePlayback> book;
    std::shared_ptr<SvgPage> vector;
    std::vector<TiffPage> directories;
    Bytes tiff;
    unsigned page=0,pages=1;
    bool partial=false,preview=false;
    const Image& frame()const{return animation?animation->image():still;}
    template<class T>void play(T&& a){
        animation=std::make_unique<ViewerPlayback>(std::forward<T>(a));
        if(animation->finished()){still=animation->image();animation.reset();}
    }
    void select(unsigned n){
        if(n>=pages)throw std::runtime_error("Page outside document");
        std::shared_ptr<SvgPage> prepared;
        if(book)still=book->page(n,&prepared);
        else {
            const auto& p=directories.at(n);
            TiffInput input{std::span<const std::uint8_t>(tiff)};
            const bool overview=std::uint64_t(p.full.width)*p.full.height>64ull*1024*1024;
            still=overview?tiff_overview(input,p):decode_tiff_region(input,p.full.offset);
            preview=overview;
        }
        vector=std::move(prepared);
        page=n;
    }
    void decode(Bytes data,bool edr=false){
        const auto avif=avif_kind(data);
        bool camera=false,base=false;
        if(alternative_raster(data)||(data.size()>=6&&data[0]=='B'&&data[1]=='P'&&
            data[2]=='G'&&data[3]==0xfb&&!(data[5]&1)))still=decode_extra(data);
        else if(data.size()>1&&data[0]==255&&data[1]==216){
            auto j=decode_jpeg_for_display(data);
            partial=j.partial;preview=j.reduction!=1;still=std::move(j.image);
        }else if(data.size()>=4&&data[0]=='I'&&data[1]=='I'&&data[2]==0xbc&&data[3]==1)
            read_jxr(data,&still,&preview);
        else if(scene_signature(data)){
            auto s=std::make_unique<ScenePlayback>(std::move(data));
            if(!s->finished())play(std::move(*s));
            else{
                still=s->take_still();vector=s->take_page();
                pages=s->pages();page=s->index();preview=s->preview()&&pages==1;
                if(pages>1||s->levels())book=std::move(s);
            }
        }else if(has_svg_signature(data)){
            bool active=false;
            read_svg(data,&still,0,0,&active);
            if(active)play(SvgPlayback(data,std::move(still)));
            else{
                vector=std::make_shared<SvgPage>();
                vector->markup.assign(reinterpret_cast<const char*>(data.data()),data.size());
            }
        }else if(avif==AvifKind::sequence||heif_timed(data)){
            try{
                if(avif==AvifKind::sequence)play(AvifPlayback(std::move(data)));
                else play(HeifPlayback(std::move(data)));
            }catch(const std::runtime_error&){
                if(data.empty())data=read_file(path);
                still=decode_for_viewer(data,camera,&base);preview=true;
            }
        }else if(avif==AvifKind::still)still=decode_avif_for_display(data,&preview);
        else if(has_jxl_signature(data)){
            JxlPlayback p(data);
            if(p.finished())still=p.release_image();else play(std::move(p));
        }else if(has_apng_control(data)){
            try{play(decode_apng_for_display(data,partial));}
            catch(const std::runtime_error&){still=decode_apng_default(data);preview=true;}
        }else if(has_png_signature(data)){
            auto png=decode_png_for_display(data);
            partial=png.partial;preview=png.embedded;still=std::move(png.image);
        }else if(has_gif_signature(data))play(decode_gif_for_display(data,partial));
        else if(has_webp_signature(data)){
            auto webp=parse_webp_for_display(data,true);
            if(webp.animated){partial=webp.partial;play(prepare_webp_playback(std::move(data)));}
            else still=decode_webp_still_for_display(data,webp.frames.front(),partial);
        }else if(data.size()>=4&&((data[0]=='I'&&data[1]=='I'&&(data[2]==42||data[2]==43)&&!data[3])||
            (data[0]=='M'&&data[1]=='M'&&!data[2]&&(data[3]==42||data[3]==43)))&&
            !science::signature(data)&&!has_cr2_signature(data)&&camera_signature(data).empty()&&!has_dng_signature(data)){
            tiff=std::move(data);
            directories=tiff_pages(std::span<const std::uint8_t>(tiff));
            pages=unsigned(directories.size());select(0);
            if(pages==1&&!preview)Bytes().swap(tiff);
        }else if(hdr_signature(data)&&!(data.size()>=12&&data[4]=='f'&&data[5]=='t')){
            ProfessionalView options;
            if(edr)options.linear=&linear;
            still=decode_hdr(data,options);
        }else{
            still=decode_for_viewer(data,camera,&base);
            preview=camera||base;
        }
        if(edr&&!partial&&!preview&&!animation&&linear.empty()&&!data.empty()&&
           (has_png_signature(data)||(data.size()>=2&&data[0]==255&&data[1]==216))&&hdr_signature(data)){
            ProfessionalView view;view.linear=&linear;
            try{still=decode_hdr(data,view);}catch(const std::exception&){linear.clear();}
        }
        if(!frame().width||!frame().height)throw std::runtime_error("No image");
    }
    explicit Media(fs::path file,bool edr=false):path(std::move(file)){
        auto bytes=read_file(path);
        science::resolve_pair(path,bytes,read_file);
        decode(std::move(bytes),edr);
    }
    Media()=default;
};
}
