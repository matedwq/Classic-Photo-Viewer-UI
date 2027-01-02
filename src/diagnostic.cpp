#include "scene.hpp"
#include "scientific_pair.hpp"
#include "diagnostic.hpp"
#include "heif_playback.hpp"
#include "heif_typed.hpp"
#include "vvc.hpp"
#include "tiff.hpp"
#include <chrono>
#include "bmff.hpp"
#include "apng_playback.hpp"
#include "avif_playback.hpp"
#include "avif_raster.hpp"
#include "camera_raw.hpp"
#include "cr2.hpp"
#include "dng.hpp"
#include "format_registry.hpp"
#include "gif_playback.hpp"
#include "image_decode.hpp"
#include "j2k.hpp"
#include "jpeg.hpp"
#include "jxl.hpp"
#include "jxr.hpp"
#include "png.hpp"
#include "professional.hpp"
#include "read_only_input.hpp"
#include "svg.hpp"
#include "thumbnail_decode.hpp"
#include "version.hpp"
#include "webp_playback.hpp"
#include <algorithm>
#include <array>
#include <fstream>
#include <locale>
#include <sstream>
#ifdef _WIN32
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <psapi.h>
#else
#include <sys/resource.h>
#endif

namespace cpv::diagnostic {
namespace {
namespace fs = std::filesystem;
using Bytes = std::span<const std::uint8_t>;
using Text = std::string_view;

// Return only literals owned by this program. Never forward a decoder's
// string, error text, metadata, path, or the input extension to the writer.
Text format_token(Text value) {
    static constexpr Text tokens[] = {
        "JPEG","BMP","JPEG 2000","JPEG XL","PNG","APNG","GIF","WebP","TIFF","HEIF","AVIF",
        "DNG","CR2","CR3","NEF","NRW","ARW","RAF","ORF","RW2","PEF","SRW","PSD","PSB",
        "EXR","HDR","TGA","DPX","CIN","PCX","DCX","ICO","CUR","ICNS","DDS","KTX","KTX2","ASTC","PVR","PKM","VTF","BLP","WAL","WAD","Basis","BPG","FLIF","JPEG-LS","JPX","JPM","MJ2","JPEG XS","WBMP","PICT","IFF PBM","ILBM","PCD","FPX","MacPaint","OTB","PDF","PS","EPS","AI","XPS","OXPS","CBZ","CBR","DjVu","PBM","PGM",
        "PPM","PNM","PAM","PFM","QOI","farbfeld","RAS","SGI","DIB","AV1","IVF/AV1",
        "MRW","SR2","RWL","ERF","MEF","3FR","SVG","FITS","XISF","DICOM","NIfTI","Analyze","NRRD","ND2","CZI","MRC","PDS","XBM","JXR","CRW","XPM","SRF","X3F","Lottie","dotLottie","SVGA","Rive","TGS","SIXEL","PIC","RLA","RPF","CPT","CDR","WMF","EMF","TinyVG","FLI","FLC","IFF ANIM","ANI","MNG","JNG","RAW","DCR","DCS","KDC","FFF","MOS","IIQ","EIP","MDC","GPR","XCF","KRA","ORA","Aseprite","MDP","K25","QOIR","SFW","SFF","HPGL","DXF","PDN","CLIP","PSPIMAGE","Affinity Photo","FB2","WPG","CUT","VIFF","FAX","XV","GBR","GIH","PAT","ABR","JBIG","JBIG2",
        "ARI","STI","CAM","PGX","ACR"
    };
    for (auto token : tokens) if (value == token) return token;
    return "UNKNOWN";
}

Text signature(Bytes b) {
    if(alternative_raster(b))return format_token(extra_info(b).format);
    if (b.size() >= 2 && b[0] == 255 && b[1] == 216) return camera_signature(b).empty()?"JPEG":"RAW";
    if (has_png_signature(b)) return has_apng_control(b) ? "APNG" : "PNG";
    if (has_gif_signature(b)) return "GIF";
    if (has_webp_signature(b)) return "WebP";
    if (has_jxl_signature(b)) return "JPEG XL";
    if (has_j2k_signature(b)) return "JPEG 2000";
    if (b.size() >= 2 && b[0]=='B' && (b[1]=='M'||b[1]=='A')) return "BMP";
    if (has_cr2_signature(b)) return "CR2";
    if (auto camera=camera_signature(b); !camera.empty()) return format_token(camera);
    if (has_dng_signature(b)) {
        try { if (dng_info(b).compression==9) return "GPR"; }
        catch (const std::runtime_error&) {}
        return "DNG";
    }
    if (jxr_signature(b)) return "JXR";
    if (scene_signature(b)) return format_token(extra_info(b).format);
    if (has_svg_signature(b)) return "SVG";
    if (b.size() >= 4 && ((b[0]=='I' && b[1]=='I' && (b[2]==42 || b[2]==43) && !b[3]) ||
                          (b[0]=='M' && b[1]=='M' && !b[2] && (b[3]==42 || b[3]==43)))) return "TIFF";
    // Distinguish the ISO/IEC 23008-12 AVC image brands from HEVC.
    if(b.size()>=16&&b[4]=='f'&&b[5]=='t'&&b[6]=='y'&&b[7]=='p'&&
       b[8]=='a'&&b[9]=='v'&&b[10]=='c'&&(b[11]=='i'||b[11]=='s'))
        return b[11]=='i'?"AVCI":"AVCS";
    if (avif_kind(b)!=AvifKind::none) return "AVIF";
    if (b.size() >= 12 && b[4]=='f' && b[5]=='t' && b[6]=='y' && b[7]=='p')
        return parse_bmff(b).heif_brand ? "HEIF" : "UNKNOWN";
    if (auto d=extra_info(b); !d.format.empty()) return format_token(d.format);
    if (professional_signature(b)) return format_token(professional_info(b).format);
    return "UNKNOWN";
}

// Walk marker boundaries, including stuffed bytes and restart markers.
// Skip all APP/COM payloads. Do not log tables, identifiers or scan bytes.
Text marker_class(unsigned m) {
    if (m>=0xe0 && m<=0xef) return "APP";
    if (m>=0xd0 && m<=0xd7) return "RESTART";
    switch (m) {
    case 0xd8:return "SOI";
    case 0xd9:return "EOI";
    case 0xdb:return "DQT";
    case 0xc4:return "DHT";
    case 0xdd:return "DRI";
    case 0xc0:case 0xc1:case 0xc2:case 0xc9:case 0xca:return "SOF";
    case 0xda:return "SOS";
    case 0xfe:return "COM";
    default:return "OTHER";
    }
}

struct Jpeg {
    Text coding="UNKNOWN", sampling="UNKNOWN", structure="MISSING_EOI";
    unsigned width{}, height{}, precision{}, channels{}, scans{};
    bool dqt{}, dht{}, dri{}, eoi{}, ends_with_eoi{};
    Text issue{}, after{}, resumed_at{}, previous="SOI";
    size_t offset{}, stopped_at{}, skipped{};
    unsigned gaps{};
    void boundary(Text kind,size_t position) {
        if (issue.empty()) {
            issue=kind;
            after=previous;
            offset=position;
        }
    }
};
Jpeg inspect_jpeg(Bytes b) {
    Jpeg j;
    j.ends_with_eoi=b.size()>=2 && b[b.size()-2]==255 && b.back()==217;
    JpegHeaderGaps gaps;
    bool entropy=false, frame=false;
    size_t p=2;
    auto word=[&](size_t i) {return unsigned(b[i])*256+b[i+1];};
    unsigned markers=0;
    while (p<b.size()) {
        if (entropy) {
            while (p<b.size() && b[p]!=255) ++p;
            if (p==b.size()) break;
        }
        j.stopped_at=p;
        if (!j.scans) {
            const auto before=p;
            const bool aligned=gaps.align(b,p);
            if (p!=before || !aligned) {
                size_t code=before;
                while (code<b.size() && b[code]==255) ++code;
                Text reason="EXPECTED_PREFIX";
                if (code!=before) {
                    if (code==b.size()) reason="UNFINISHED_MARKER";
                    else if (!b[code]) reason="STUFFED_ZERO";
                    else if (b[code]>=208 && b[code]<=215) reason="STRAY_RESTART";
                }
                j.boundary(reason,before);
                if (!aligned) {j.structure="BAD_MARKER";break;}
                ++j.gaps;
                j.skipped=gaps.skipped;
            }
        }
        if (b[p]!=255) {j.structure="BAD_MARKER";break;}
        j.stopped_at=p;
        while (p<b.size() && b[p]==255) ++p;
        if (p==b.size()) break;
        const unsigned m=b[p++];
        if (entropy && (m==0 || (m>=208 && m<=215))) continue;
        entropy=false;
        if (++markers>65536) {j.structure="MARKER_LIMIT";break;}
        if (m==217) {j.eoi=true;j.structure=!frame?"NO_FRAME":!j.scans?"NO_SCAN":"EOI_FOUND";break;}
        if (m==1) continue;
        if (!m || (m>=208 && m<=216)) {
            j.boundary(m==216?"SECOND_SOI":m?"STRAY_RESTART":"STUFFED_ZERO",j.stopped_at);
            j.structure="BAD_MARKER";
            break;
        }
        if (j.gaps && j.resumed_at.empty()) j.resumed_at=marker_class(m);
        if (b.size()-p<2) {j.structure="SHORT_LENGTH";break;}
        const unsigned n=word(p);
        if (n<2 || n>b.size()-p) {j.structure="BAD_SEGMENT_LENGTH";break;}
        if (m>=192 && m<=207 && m!=196 && m!=200 && m!=204 && !frame) {
            if (n<8) {j.structure="SHORT_FRAME";break;}
            frame=true;
            switch (m) {
            case 192:j.coding="BASELINE";break;
            case 193:j.coding="EXTENDED";break;
            case 194:j.coding="PROGRESSIVE";break;
            case 195:j.coding="LOSSLESS";break;
            case 201:case 202:case 203:j.coding="ARITHMETIC";break;
            default:j.coding="OTHER";break;
            }
            j.precision=b[p+2];j.height=word(p+3);j.width=word(p+5);j.channels=b[p+7];
            if(!j.height&&(m==192||m==193||m==194))j.height=jpeg_scan_lines(b.subspan(p+n));
            if (n!=8+3*j.channels) {j.structure="BAD_FRAME_LENGTH";break;}
            if (j.channels==1) j.sampling="GRAY";
            if (j.channels==3 && b[p+12]==17 && b[p+15]==17) {
                switch (b[p+9]) {
                case 17:j.sampling="4:4:4";break;
                case 33:j.sampling="4:2:2";break;
                case 34:j.sampling="4:2:0";break;
                case 18:j.sampling="4:4:0";break;
                case 65:j.sampling="4:1:1";break;
                }
            }
        }
        j.previous=marker_class(m);
        if (m==218) {++j.scans;entropy=true;}
        if (m==219) j.dqt=true;
        if (m==196) j.dht=true;
        if (m==221) j.dri=true;
        p+=n;
    }
    if (!j.eoi && j.structure=="MISSING_EOI") j.stopped_at=b.size();
    return j;
}

Text category(Text reason) {
    // Never serialize what(), even when it appears to contain a constant.
    for (const auto& [key,token] : std::initializer_list<std::pair<Text,Text>>{
        {"DEFLATE","DEFLATE"},{"document","DOCUMENT"},{"static SVG","VECTOR"},{"budget","LIMIT"},{"limit","LIMIT"},{"too large","LIMIT"},{"precision","SAMPLE_PRECISION"},
        {"Huffman","HUFFMAN"},{"DHT","HUFFMAN"},{"DQT","QUANTIZATION"},{"quant","QUANTIZATION"},
        {"restart","RESTART"},{"truncated","TRUNCATED"},{"refinement","REFINEMENT"},
        {"progressive","PROGRESSIVE_SCAN"},{"entropy","ENTROPY"},{"AC run","AC_RUN"},
        {"DC predictor","DC_PREDICTOR"},{"scan","SCAN"},{"sampling","SAMPLING"},{"table","TABLE"},
        {"color","COLOR"},{"dimensions","DIMENSIONS"},{"segment","SEGMENT"},{"marker","MARKER"},
        {"signature","SIGNATURE"},{"unsupported","UNSUPPORTED"},{"Unsupported","UNSUPPORTED"}})
        if (reason.find(key)!=Text::npos) return token;
    return "DECODE_ERROR";
}

Text failure() {
    try {throw;}
    catch (const ThumbnailError& e) {
        switch (e.reason()) {
        case ThumbnailFailure::budget:return "LIMIT";
        case ThumbnailFailure::invalid:return "INVALID";
        case ThumbnailFailure::unsupported:return "UNSUPPORTED";
        case ThumbnailFailure::stream:return "READ_ERROR";
        case ThumbnailFailure::busy:return "BUSY";
        case ThumbnailFailure::timeout:return "TIMEOUT";
        case ThumbnailFailure::cancelled:return "CANCELLED";
        }
        return "THUMBNAIL_ERROR";
    }
    catch (const std::bad_alloc&) {return "MEMORY_LIMIT";}
    catch (const std::runtime_error& e) {return category(e.what());}
    catch (...) {return "INTERNAL_ERROR";}
}

struct Result {
    Text format="UNKNOWN", view="FAILED", error="NONE", thumb="FAILED", thumb_error="NONE";
    unsigned width{},height{};
    Jpeg jpeg;
    unsigned pages{};
    Text stage{};
    Text profile="UNKNOWN",compression="UNKNOWN",layout,thumbResult;
    unsigned depth{},checked{},thumbWidth{},thumbHeight{},thumbScale{};
    Text thumbSource;
    bool savedComposite=false;
    Text unit="IMAGE",detail="NOT_RUN";
    std::uint64_t viewer_us{},thumb_us{},detail_us{},read_us{};
};

using Clock=std::chrono::steady_clock;
std::uint64_t elapsed(Clock::time_point start){
    return std::chrono::duration_cast<std::chrono::microseconds>(Clock::now()-start).count();
}

// High water mark for the process, including earlier files in a folder.
std::uint64_t peak_kib(){
#ifdef _WIN32
    PROCESS_MEMORY_COUNTERS counters{};
    if(GetProcessMemoryInfo(GetCurrentProcess(),&counters,sizeof(counters)))
        return counters.PeakWorkingSetSize/1024;
#else
    rusage usage{};
    if(!getrusage(RUSAGE_SELF,&usage)){
#ifdef __APPLE__
        return usage.ru_maxrss/1024;
#else
        return usage.ru_maxrss;
#endif
    }
#endif
    return 0;
}

// Only fixed coding tokens and validated sample precision leave the parser.
void coding(Bytes b,Result& r){
    if(r.format=="JPEG"){
        r.profile=r.jpeg.coding;
        r.depth=r.jpeg.precision;
        if(r.jpeg.coding=="ARITHMETIC")r.compression="ARITHMETIC";
        else if(r.jpeg.dht)r.compression="HUFFMAN";
    }else if((r.format=="PNG"||r.format=="APNG")&&b.size()>=33){
        if(b[26]==0)r.compression="DEFLATE";
        if(b[28]<2)r.layout=b[28]?"ADAM7":"ROWS";
        switch(b[24]){case 1:case 2:case 4:case 8:case 16:r.depth=b[24];}
        switch(b[25]){
        case 0:r.profile="GRAY";break;
        case 2:r.profile="RGB";break;
        case 3:r.profile="INDEXED";break;
        case 4:r.profile="GRAY_ALPHA";break;
        case 6:r.profile="RGBA";break;
        }
    }else if(r.format=="WebP"){
        const auto c=parse_webp_for_display(b,true);
        r.profile=c.animated?"ANIMATED":c.extended?"EXTENDED":"SIMPLE";
        for(const auto& frame:c.frames){
            Text method=frame.codec==WebpCodec::vp8?"VP8":"VP8L";
            if(r.compression!="UNKNOWN"&&r.compression!=method){r.compression="MIXED";break;}
            r.compression=method;
        }
        r.depth=8;
    }else if(r.format=="TIFF"){
        const auto t=tiff_coding(b);
        r.depth=t.depth;
        switch(t.photometric){
        case 0:case 1:r.profile="GRAY";break;
        case 2:r.profile="RGB";break;
        case 3:r.profile="PALETTE";break;
        case 5:r.profile="SEPARATED";break;
        case 6:r.profile="YCBCR";break;
        case 8:r.profile="CIELAB";break;
        case 9:r.profile="ICCLAB";break;
        case 10:r.profile="ITULAB";break;
        }
        switch(t.compression){
        case 1:r.compression="NONE";break;
        case 2:case 3:case 4:r.compression="CCITT";break;
        case 5:r.compression="LZW";break;
        case 6:case 7:r.compression="JPEG";break;
        case 8:case 32946:r.compression="DEFLATE";break;
        case 32773:r.compression="PACKBITS";break;
        }
    }else if(r.format=="AVIF"){
        r.compression="AV1";
        auto info=inspect_avif_for_display(b);
        r.depth=info.depth;
        r.profile=info.profile==0?"MAIN":info.profile==1?"HIGH":info.profile==2?"PROFESSIONAL":"UNKNOWN";
    }else if(r.format=="HEIF"){
        auto file=parse_bmff(b);
        constexpr auto vvic=fourcc('v','v','i','c');
        if(file.major_brand==vvic||std::ranges::find(file.compatible_brands,vvic)!=file.compatible_brands.end()){
            const auto still=inspect_vvc_still(b);
            r.depth=still.depth;
            r.compression="VVC";
            return;
        }
        auto h=parse_heif_for_display(b);
        auto id=h.graph.items.primary_id;
        for(const auto& ref:h.graph.references)
            if(ref.from==id&&ref.type==fourcc('d','i','m','g')&&!ref.to.empty()){id=ref.to.front();break;}
        for(const auto& a:h.graph.associations)if(a.item_id==id&&a.property_index){
            if(auto* c=std::get_if<HevcConfig>(&h.values.at(a.property_index-1))){
                r.depth=c->luma_depth;
                r.compression="HEVC";
                r.profile=c->profile_idc==1?"MAIN":c->profile_idc==2?"MAIN_10":
                          c->profile_idc==3?"MAIN_STILL":"OTHER";
                break;
            }
        }
    }else if(r.format=="GIF"){
        r.layout=b[4]=='9'?"GIF89A":"GIF87A";
        r.compression="LZW";
        r.profile="INDEXED";
    }else if(r.format=="JPEG XL"){
        r.compression="JPEG_XL";
    }else if(r.format=="BMP"||r.format=="DIB"){
        const unsigned offset=r.format=="DIB"?0:b.size()>=2&&b[1]=='A'?28:14;
        if(offset>b.size()||b.size()-offset<12)return;
        b=b.subspan(offset);
        if(b[1]||b[2]||b[3]||b.size()<b[0])return;
        switch(b[0]){
        case 12:r.profile="CORE";break;
        case 16:case 64:r.profile="OS2";break;
        case 40:r.profile="BITMAPINFOHEADER";break;
        case 52:case 56:r.profile="BITFIELDS";break;
        case 108:r.profile="V4";break;
        case 124:r.profile="V5";break;
        default:return;
        }
        r.layout=b[0]!=12&&(b[11]&128)?"TOP_DOWN":"BOTTOM_UP";
        const unsigned pos=b[0]==12?10:14;
        if(!b[pos+1])switch(b[pos]){
            case 1:case 2:case 4:case 8:case 16:case 24:case 32:case 64:r.depth=b[pos];
        }
        if(b[0]<=16)r.compression="NONE";
        else if(!b[17]&&!b[18]&&!b[19]){
            switch(b[16]){
            case 0:r.compression="NONE";break;
            case 1:r.compression="RLE8";break;
            case 2:r.compression="RLE4";break;
            case 3:r.compression="BITFIELDS";break;
            case 4:r.compression=b[0]==64?"RLE24":"JPEG";break;
            case 5:r.compression="PNG";break;
            case 6:r.compression="ALPHA_BITFIELDS";break;
            }
        }
    }
}

// Match explicit open in main.cpp. A first image is not a promise that
// every frame of an animation or every page of a document is decodable.
void first_image(Bytes b, Result& r) {
    auto accept=[&](const Image& im,Text status="OK") {
        if (!im.width || !im.height || im.pixels.size()!=std::uint64_t(im.width)*im.height*4)
            throw std::runtime_error("Image dimensions");
        r.width=im.width;r.height=im.height;r.view=status;
    };
    bool preview=false, partial=false;
    if(alternative_raster(b)){
        accept(decode_extra(b));
    }else if (r.format=="BPG"&&b.size()>=6&&(b[5]&1)) {
        accept(decode_extra(b),"POSTER");
    }else if (b.size()>=2 && b[0]==255 && b[1]==216 && camera_signature(b).empty()) {
        r.format="JPEG";
        r.jpeg=inspect_jpeg(b);
        {
            auto d=decode_jpeg_for_display(b);
            partial=d.partial;
            accept(d.image,partial?"PARTIAL":d.reduction>1?"PREVIEW":"OK");
        }
        if (partial) {
            try {(void)decode_jpeg(b);}
            catch (...) {r.error=failure();}
        }
    } else if (r.format=="JXR") {
        Image image;
        read_jxr(b,&image,&preview);
        accept(image,preview?"PREVIEW":"OK");
    } else if (scene_signature(b)) {
        r.stage="INDEX";
        auto scene=parse_scene(b);
        r.format=format_token(scene.info.format);
        r.pages=scene.pages;
        r.stage="FIRST_PAGE";
        auto image=scene.draw(0,0);
        r.savedComposite=scene.savedComposite||
            (scene.projection&&*scene.projection==Scene::Projection::merged);
        const bool low=scene.projection?*scene.projection==Scene::Projection::thumbnail:scene.preview;
        accept(image,low?"PREVIEW":"OK");
        r.stage="COMPLETE";
    } else if (has_svg_signature(b)) {
        Image image;
        read_svg(b,&image,0);
        accept(image);
    } else if (avif_kind(b)==AvifKind::sequence) {
        try {accept(AvifPlayback(b).image());}
        catch (const std::runtime_error&) {accept(decode_for_viewer(b,preview),"POSTER");}
    } else if (avif_kind(b)==AvifKind::still) {
        bool partial=false;
        auto image=decode_avif_for_display(b,&preview,3,nullptr,&partial);
        accept(image,partial?"PARTIAL":preview?"BASE_LAYER":"OK");
    } else if (has_jxl_signature(b)) {
        accept(JxlPlayback(b).image());
    } else if (has_apng_control(b)) {
        try{bool recovered=false;ApngPlayback player(decode_apng_for_display(b,recovered));accept(player.image(),recovered?"PARTIAL":"OK");}
        catch(const std::runtime_error&){accept(decode_apng_default(b),"POSTER");}
    } else if (has_png_signature(b)) {
        auto d=decode_png_for_display(b);
        const bool overview=b.size()>=24&&png_display_height(b)>d.image.height;
        accept(d.image,d.embedded?"EMBEDDED":d.partial?"PARTIAL":overview?"PREVIEW":"OK");
    } else if (has_gif_signature(b)) {
        GifPlayback player(decode_gif_for_display(b,partial));
        accept(player.image(),partial?"PARTIAL":"OK");
    } else if (has_webp_signature(b)) {
        const auto d=parse_webp_for_display(b,true);
        if (d.animated){
            auto playback=prepare_webp_playback(b);
            partial=playback.partial;
            accept(WebpPlayback(std::move(playback)).image(),partial?"PARTIAL":"OK");
        }
        else {
            auto image=decode_webp_still_for_display(b,d.frames.front(),partial);
            accept(image,partial?"PARTIAL":"OK");
        }
    } else {
        bool incomplete=false;
        bool base=false;
        auto image=decode_for_viewer(b,preview,&base,&incomplete,&r.savedComposite);
        accept(image,incomplete?"PARTIAL":(preview||base)?"PREVIEW":"OK");
    }
}

// One presentation cycle, including compositing. Do not count a loop back
// to frame zero. A later error must not hide a usable first image or poster.
void check_all(Bytes b,Result& r,const Progress& progress){
    std::uint64_t pixels=0;
    auto more=[&]{
        if(progress.cancel){r.detail="CANCELLED";return false;}
        if(r.checked>=10000||pixels>=(1ull<<34)){r.detail="LIMIT";return false;}
        return true;
    };
    auto count=[&](const Image& im){
        if(!im.width||!im.height||im.pixels.size()!=std::uint64_t(im.width)*im.height*4)
            throw std::runtime_error("Invalid dimensions");
        pixels+=std::uint64_t(im.width)*im.height;
        ++r.checked;
    };
    auto frames=[&](auto player){
        r.unit="FRAME";
        count(player.image());
        while(!player.finished()&&more()){
            if(!player.advance()||player.completed_plays()||!player.index())break;
            count(player.image());
        }
    };
    r.detail=r.view=="OK"?"OK":r.view;
    if(!more())return;
    if(r.format=="TIFF"){
        r.unit="PAGE";
        auto pages=tiff_pages(b);
        r.pages=unsigned(pages.size());
        for(auto& page:pages){
            if(!more())break;
            if(std::uint64_t(page.full.width)*page.full.height>64ull*1024*1024){
                count(tiff_overview(b,page));
                r.detail="OVERVIEW";
            }else{
                try{count(decode_tiff_region(b,page.full.offset));}
                catch(const std::runtime_error&){
                    if(pages.size()!=1)throw;
                    count(recover_tiff_rows(b,page.full.offset));r.detail="PARTIAL";
                }
            }
        }
    }else if(scene_signature(b)&&!alternative_raster(b)){
        ScenePlayback doc(b);
        if(doc.pages()>1){
            r.unit="PAGE";
            for(unsigned i=0;i<doc.pages()&&more();++i)count(doc.page(i));
        }else if(!doc.finished())frames(std::move(doc));
        else count(doc.image());
    }else if(has_gif_signature(b)){
        bool partial=false;
        frames(GifPlayback(decode_gif_for_display(b,partial)));
        if(partial&&r.detail=="OK")r.detail="PARTIAL";
    }else if(has_apng_control(b)){
        bool partial=false;
        frames(ApngPlayback(decode_apng_for_display(b,partial)));
        if(partial&&r.detail=="OK")r.detail="PARTIAL";
    }else if(has_webp_signature(b)&&parse_webp_for_display(b,true).animated){
        auto webp=prepare_webp_playback(b);
        if(webp.partial)r.detail="PARTIAL";
        frames(WebpPlayback(std::move(webp)));
    }else if(has_jxl_signature(b))frames(JxlPlayback(b));
    else if(avif_kind(b)==AvifKind::sequence)frames(AvifPlayback(b));
    else if((r.format=="HEIF"||r.format=="AVCS")&&heif_timed(b))frames(HeifPlayback(b));
    else if(has_svg_signature(b)){
        bool active=false;
        Image first;
        read_svg(b,&first,0,0,&active);
        if(active)frames(SvgPlayback(b,std::move(first)));
        else count(first);
    }else r.checked=1;
}

class Source final : public ThumbnailInputStream {
    std::ifstream file;
    std::uint64_t size{};
public:
    explicit Source(const fs::path& path):file(path,std::ios::binary|std::ios::ate) {
        auto end=file.tellg();
        if (end<0) throw std::runtime_error("Read");
        size=static_cast<std::uint64_t>(end);
        rewind();
    }
    bool length(std::uint64_t& n) override {n=size;return true;}
    bool seek(std::uint64_t offset) override {
        file.clear();
        return offset<=size && bool(file.seekg(static_cast<std::streamoff>(offset)));
    }
    void rewind() override {
        if (!seek(0)) throw std::runtime_error("Read");
    }
    ThumbnailReadResult read(std::span<std::uint8_t> dst) override {
        file.read(reinterpret_cast<char*>(dst.data()),static_cast<std::streamsize>(dst.size()));
        if (file.bad() || (file.fail() && !file.eof())) throw std::runtime_error("Read");
        return {static_cast<size_t>(file.gcount()),file.eof()};
    }
};

// Header evidence only, never a pixel decoder or a file association.
// Restrict these descriptions to observed layouts. Neither a short magic
// nor a suffix is sufficient to classify an arbitrary failed input.
struct MapHeader { Text format,profile; };
MapHeader map_header(Bytes b) noexcept {
    if(b.size()<64)return {};
    auto match=[&](std::size_t at,Text s){
        return std::equal(s.begin(),s.end(),b.begin()+at);
    };
    auto u16=[&](unsigned i){return (unsigned(b[i])<<8)|b[i+1];};
    auto u32=[&](unsigned i){return (u16(i)<<16)|u16(i+2);};
    if(match(0,"msid")){
        if(u32(4)==0x01000100&&u16(8)==0&&b[10]&&b[14]&&u32(15)&&u32(19))
            return {"MrSID","MG2"};
        if(u32(4)==0x03001a71&&u16(8)==0x0103&&u32(14)==40&&b[25]&&u32(26)&&u32(30))
            return {"MrSID","MG3"};
    }
    if(u32(0)==16&&match(4,"ecw ")&&u32(8)==0x0a0d870a&&u32(12)==3&&
       u32(16)==24&&match(20,"ftypecw ")&&u32(28)==3&&match(32,"ecw ECW3"))
        return {"ECW","V3"};
    if(u16(0)==0x6502&&b[2]==1&&(b[3]==1||b[3]==2)&&b[4]&&b[4]<=32&&b[5]==4&&
       u32(6)&&u32(10)&&u16(14)==(b[3]==1?1u:3u)&&u16(16)==1&&
       u16(18)&&u16(20)&&u16(22))
        return {"ECW","V2"};
    return {};
}

std::wstring_view registered(const fs::path&);
void check_file(const fs::path& path, Result& r,Scope scope,const Progress& progress) {
    MapHeader header{};
    Source source(path);
    std::uint64_t n;
    source.length(n);
    if (!n) {r.error=r.thumb_error="EMPTY";return;}
    if (n>image_input_limit&&n<=sony_arq_limit&&registered(path)==L".arq"){
        auto start=Clock::now();
        try{
            auto im=decode_sony_arq({n,&source,[](void* ctx,std::uint64_t p,std::span<std::uint8_t> dest){
                auto& f=*static_cast<Source*>(ctx);
                if(!f.seek(p)||f.read(dest).bytes!=dest.size())throw std::runtime_error("Read");
            }});
            r.width=im.width;r.height=im.height;r.view="OK";r.format="ARQ";
            if(scope==Scope::all)r.detail="OK";
        }catch(...){r.error=failure();}
        r.viewer_us=elapsed(start);
    }else if (n>image_input_limit) r.error="INPUT_LIMIT";
    else try {
        const auto readStart=Clock::now();
        std::vector<std::uint8_t> bytes(static_cast<size_t>(n));
        if (source.read(bytes).bytes!=n) r.error="READ_ERROR";
        else {
            science::resolve_pair(path,bytes,[](const fs::path& other){
                Source sibling(other);
                std::uint64_t size{};
                sibling.length(size);
                if(size>image_input_limit)throw std::runtime_error("Read");
                std::vector<std::uint8_t> data(static_cast<size_t>(size));
                if(sibling.read(data).bytes!=size)throw std::runtime_error("Read");
                return data;
            });
            r.read_us=elapsed(readStart);
            // Keep a container hint even when the PDF page tree cannot be parsed.
            if (bytes.size()>=5 && Text(reinterpret_cast<const char*>(bytes.data()),5)=="%PDF-")
                r.format="PDF";
            else try {r.format=signature(bytes);} catch (...) {} // Failed inspection must never gate decoding.
            auto start=Clock::now();
            try {first_image(bytes,r);}
            catch(const science::NoDicomPixels&){
                r.format="DICOM";r.view="NO_PIXEL_DATA";r.stage="COMPLETE";
                r.thumb="NOT_APPLICABLE";r.viewer_us=elapsed(start);
                return;
            } catch (...) {r.error=failure();}
            r.viewer_us=elapsed(start);
            if(r.view=="FAILED"&&r.format=="UNKNOWN")header=map_header(bytes);
            try {coding(bytes,r);} catch (...) {} // inspection is independent of decoding
            if(scope==Scope::all&&r.view!="FAILED"){
                start=Clock::now();
                try {check_all(bytes,r,progress);} catch (...) {r.detail=failure();}
                r.detail_us=elapsed(start);
            }
        }
    } catch (const std::bad_alloc&) {r.error="MEMORY_LIMIT";}
      catch (...) {r.error="READ_ERROR";}
    // Rewind the same handle after releasing the display raster. Retain the
    // shell's independent encoded byte limit and oversized RAW preview policy.
    if(progress.cancel){r.thumb_error="CANCELLED";return;}
    const auto start=Clock::now();
    try {
        source.rewind();
        auto t=decode_thumbnail_stream(source,256);
        if(t.info.path.contains("partial"))r.thumbResult="PARTIAL";
        else if(t.info.path.contains("preview"))r.thumbResult="PREVIEW";
        if (r.format=="UNKNOWN") r.format=format_token(t.info.format);
        if (t.bitmap.width && t.bitmap.height && std::max(t.bitmap.width,t.bitmap.height)<=256&&
            t.bitmap.pixels.size()==4ull*t.bitmap.width*t.bitmap.height){
            r.thumb="OK";
            r.thumbWidth=t.bitmap.width;
            r.thumbHeight=t.bitmap.height;
            // Classify only known internal routes. Never copy a path or file field.
            const auto route=t.info.path;
            if(route.contains("partial"))r.thumbSource="PARTIAL";
            else if(route.contains("preview")||route=="camera-small-jpeg"||
                    route=="heif-thumbnail-item"||route=="png-embedded")r.thumbSource="EMBEDDED";
            else if(route=="jpeg-reduced-idct")r.thumbSource="REDUCED_IDCT";
            else if(route.contains("first-frame")||route=="apng-first-rectangle")r.thumbSource="FIRST_FRAME";
            else if(route.contains("streamed")||route.contains("sparse"))r.thumbSource="STREAMED";
            else if(route.contains("reduced"))r.thumbSource="REDUCED";
            else r.thumbSource="DECODED";
            if(t.info.jpeg_denominator>1)r.thumbScale=t.info.jpeg_denominator;
        }else r.thumb_error="INVALID_OUTPUT";
    } catch (...) {r.thumb_error=failure();}
    r.thumb_us=elapsed(start);
    if(!header.format.empty()&&r.thumb=="FAILED"){
        r.format=header.format;
        r.profile=header.profile;
        // Preserve independent resource, cancellation and I/O failures.
        if(r.error=="DECODE_ERROR"||r.error=="SIGNATURE"||r.error=="UNSUPPORTED")
            r.error="UNSUPPORTED_FORMAT";
        if(r.thumb_error=="INVALID"||r.thumb_error=="UNSUPPORTED")
            r.thumb_error="UNSUPPORTED_FORMAT";
    }
}

std::wstring_view registered(const fs::path& path) {
    auto ext=path.extension().u8string();
    for (auto& c : ext) if (c>=u8'A' && c<=u8'Z') c+=u8'a'-u8'A';
    for (const auto& item : registered_formats)
        if (std::ranges::equal(item.extension,ext)) return item.extension;
    return {};
}

void append(std::ostream& out, Report& stats, const Result& r, std::wstring_view registered_ext) {
    ++stats.files;
    if (r.view=="OK") ++stats.opened;
    else if (r.view=="NO_PIXEL_DATA") ++stats.no_pixels;
    else if (r.view=="FAILED") ++stats.failed;
    else ++stats.recovered;
    if (r.thumb!="OK"&&r.thumb!="NOT_APPLICABLE") ++stats.thumbnail_failures;
    out<<"\r\n[Item "<<stats.files<<"]\r\nType hint: ";
    if (registered_ext.empty()) out<<"OTHER";
    else for (auto c : registered_ext) out<<static_cast<char>(c);
    out<<"\r\nDetected: "<<r.format<<"\r\n";
    out<<"Profile: "<<r.profile<<"\r\nCompression: "<<r.compression<<"\r\n";
    // Only registered aliases and the fixed decoder vocabulary are used.
    // Never include the actual extension of an unregistered file.
    if(!registered_ext.empty()&&r.format!="UNKNOWN"){
        const auto e=registered_ext;
        const bool known=r.format=="JPEG"||r.format=="BMP"||r.format=="DIB"||
            r.format=="PNG"||r.format=="APNG"||r.format=="GIF"||r.format=="WebP"||r.format=="TIFF";
        if(known){
            const bool match=r.format=="JPEG"?(e==L".jpg"||e==L".jpeg"||e==L".jfif"||e==L".jpe"||e==L".jif"||e==L".jfi"):
                r.format=="PNG"||r.format=="APNG"?(e==L".png"||e==L".apng"):
                r.format=="GIF"?e==L".gif":r.format=="WebP"?e==L".webp":
                r.format=="TIFF"?(e==L".tif"||e==L".tiff"||e==L".btf"||e==L".tf8"||e==L".bigtiff"):
                (e==L".bmp"||e==L".dib");
            out<<"Extension matches signature: "<<(match?"YES":"NO")<<"\r\n";
        }
    }
    if(!r.layout.empty())out<<"Layout: "<<r.layout<<"\r\n";
    if(!r.thumbResult.empty())out<<"Thumbnail recovery: "<<r.thumbResult<<"\r\n";
    if(r.depth)out<<"Sample bits: "<<r.depth<<"\r\n";
    if (!r.stage.empty()) {
        out<<"Scene stage: "<<r.stage<<"\r\n";
        if (r.pages) out<<"Indexed pages: "<<r.pages<<"\r\n";
    }
    if (r.format=="JPEG") {
        const auto& j=r.jpeg;
        out<<"JPEG coding: "<<j.coding<<"\r\n";
        if (j.width && j.height)
            out<<"JPEG frame: "<<j.width<<"x"<<j.height<<"\r\n";
        if (j.coding!="UNKNOWN")
            out<<"JPEG precision: "<<j.precision<<"\r\nComponents: "<<j.channels
               <<"\r\nSampling: "<<j.sampling<<"\r\n";
        const bool stopped=!j.eoi && j.structure!="MISSING_EOI";
        const auto flag=[&](bool seen) {return seen?"1":stopped?"NOT_REACHED":"0";};
        out<<"Scans seen: "<<j.scans
           <<"\r\nDQT: "<<flag(j.dqt)<<"\r\nDHT: "<<flag(j.dht)<<"\r\nDRI: "<<flag(j.dri)
           <<"\r\nEOI: "<<flag(j.eoi)<<"\r\nStructure: "<<j.structure<<"\r\n";
        if (!j.issue.empty()) {
            out<<"First boundary issue: "<<j.issue<<"\r\nOffset: "<<j.offset
               <<"\r\nAfter: "<<j.after<<"\r\nResumed at: "<<(j.resumed_at.empty()?"NONE":j.resumed_at)
               <<"\r\nHeader gaps: "<<j.gaps<<"\r\nBytes skipped: "<<j.skipped<<"\r\n";
        }
        if (stopped)
            out<<"Stopped at: "<<j.stopped_at<<"\r\nLast segment: "<<j.previous<<"\r\n";
        if (!j.eoi)
            out<<"Ends with EOI: "<<(j.ends_with_eoi?"YES":"NO")<<"\r\n";
    }
    out<<"Viewer: "<<r.view<<"\r\n";
    if (r.width && r.height) out<<"Decoded: "<<r.width<<"x"<<r.height<<"\r\n";
    if(r.savedComposite)out<<"Viewer source: SAVED_COMPOSITE\r\n";
    if (r.error!="NONE") out<<"Viewer code: "<<r.error<<"\r\n";
    out<<"Thumbnail 256: "<<r.thumb<<"\r\n";
    if(r.thumbWidth)out<<"Thumbnail output: "<<r.thumbWidth<<"x"<<r.thumbHeight
        <<"\r\nThumbnail source: "<<r.thumbSource<<"\r\n";
    if(r.thumbScale)out<<"Thumbnail JPEG scale: 1/"<<r.thumbScale<<"\r\n";
    if (r.thumb_error!="NONE") out<<"Thumbnail code: "<<r.thumb_error<<"\r\n";
    if(r.detail!="NOT_RUN"){
        out<<"Full check: "<<r.detail<<"\r\nUnit: "<<r.unit<<"\r\nChecked: "<<r.checked
           <<"\r\nFull check us: "<<r.detail_us<<"\r\n";
    }
    out<<"Viewer decode us: "<<r.viewer_us<<"\r\nThumbnail us: "<<r.thumb_us<<"\r\n";
    if(r.read_us)out<<"Viewer input read us: "<<r.read_us<<"\r\n";
}

bool available(const fs::path& p) {
#ifdef _WIN32
    const auto drive=p.root_path().native();
    if (drive.size()!=3 || drive[1]!=L':' || GetDriveTypeW(drive.c_str())==DRIVE_REMOTE)
        return false;
    const auto attrs=GetFileAttributesW(p.c_str());
    return attrs!=INVALID_FILE_ATTRIBUTES && !(attrs & (FILE_ATTRIBUTE_REPARSE_POINT |
           FILE_ATTRIBUTE_OFFLINE | FILE_ATTRIBUTE_DEVICE));
#else
    std::error_code ec;
    return !fs::is_symlink(fs::symlink_status(p,ec)) && !ec;
#endif
}

struct Scan {
    Progress& progress;
    Report stats;
    std::ostringstream out;
    Scope scope;
    bool stop() {
        if (progress.cancel || stats.files>=10000) stats.stopped=true;
        return stats.stopped;
    }
    void visit(const fs::path& p,unsigned depth) {
        if (stop()) return;
        std::error_code ec;
        if (!available(p)) {++stats.skipped;return;}
        auto type=fs::symlink_status(p,ec);
        if (ec) {++stats.skipped;return;}
        if (fs::is_directory(type)) {
            if (depth>=64) {++stats.skipped;return;}
            fs::directory_iterator it(p,ec), end;
            while (!ec && it!=end && !stop()) {
                visit(it->path(),depth+1);
                it.increment(ec);
            }
            if (ec) ++stats.skipped;
            return;
        }
        if (!fs::is_regular_file(type)) {++stats.skipped;return;}
        auto hint=registered(p);
        if (depth && hint.empty()) return;
        Result r;
        try {check_file(p,r,scope,progress);}
        catch (...) {r.error=r.thumb_error="READ_ERROR";}
        append(out,stats,r,hint);
        progress.processed=stats.files;
    }
};
} // namespace

Report scan(const std::vector<fs::path>& inputs, Progress& progress,Scope scope) {
    Scan s{progress,{},{},scope};
    s.out.imbue(std::locale::classic());
    s.out.exceptions(std::ios::badbit|std::ios::failbit);
    s.out<<"ClassicPhotoDiagnostic 2 / report 3\r\nViewer core: ";
    for (auto c:version_text) if (c) s.out<<static_cast<char>(c);
    s.out<<(scope==Scope::all?"\r\nScope: all frames or pages and native thumbnail\r\n":
                              "\r\nScope: first image and native thumbnail\r\n");
    for (const auto& p:inputs) {
        if (s.stop()) break;
        std::error_code ec;
        auto path=fs::absolute(p,ec);
        if (ec) {++s.stats.skipped; continue;}
        s.visit(path.lexically_normal(),0);
    }
    auto& r=s.stats;
    s.out<<"\r\n[Summary]\r\nFiles: "<<r.files<<"\r\nOpened: "<<r.opened
         <<"\r\nPartial or preview: "<<r.recovered<<"\r\nFailed: "<<r.failed
         <<"\r\nDICOM without pixels: "<<r.no_pixels<<"\r\nThumbnail failures: "<<r.thumbnail_failures<<"\r\nSkipped or inaccessible: "<<r.skipped
         <<"\r\nStopped early: "<<(r.stopped?"YES":"NO")<<"\r\n";
    if(auto peak=peak_kib())s.out<<"Process peak KiB: "<<peak<<"\r\n";
    r.text=std::move(s.out).str();
    return std::move(r);
}
} // namespace cpv::diagnostic
