#include "scene.hpp"
#include "scientific_pair.hpp"
#include "diagnostic.hpp"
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
        "MRW","SR2","RWL","ERF","MEF","3FR","SVG","FITS","DICOM","NIfTI","Analyze","NRRD","CZI","MRC","PDS","XBM","JXR","CRW","XPM","SRF","X3F","Lottie","dotLottie","TGS","SIXEL","PIC","RLA","RPF","CPT","CDR","WMF","EMF","TinyVG","FLI","FLC","IFF ANIM","ANI","MNG","JNG","RAW","DCR","KDC","FFF","MOS","IIQ","MDC","GPR","XCF","KRA","ORA","Aseprite","PDN","CLIP","PSPIMAGE","Affinity Photo","FB2","WPG","CUT","VIFF","FAX","XV","GBR","GIH","PAT","ABR","JBIG","JBIG2"
    };
    for (auto token : tokens) if (value == token) return token;
    return "UNKNOWN";
}

Text signature(Bytes b) {
    if(alternative_raster(b))return format_token(extra_info(b).format);
    if (b.size() >= 2 && b[0] == 255 && b[1] == 216) return "JPEG";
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
    if (b.size() >= 4 && b[0]=='I' && b[1]=='I' && b[2]==188 && b[3]==1) return "JXR";
    if (scene_signature(b)) return format_token(extra_info(b).format);
    if (has_svg_signature(b)) return "SVG";
    if (b.size() >= 4 && ((b[0]=='I' && b[1]=='I' && (b[2]==42 || b[2]==43) && !b[3]) ||
                          (b[0]=='M' && b[1]=='M' && !b[2] && (b[3]==42 || b[3]==43)))) return "TIFF";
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
};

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
    }else if (b.size()>=2 && b[0]==255 && b[1]==216) {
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
        accept(scene.draw(0,0),scene.preview?"PREVIEW":"OK");
        r.stage="COMPLETE";
    } else if (has_svg_signature(b)) {
        Image image;
        read_svg(b,&image,0);
        accept(image);
    } else if (avif_kind(b)==AvifKind::sequence) {
        try {accept(AvifPlayback(b).image());}
        catch (const std::runtime_error&) {accept(decode_for_viewer(b,preview),"POSTER");}
    } else if (avif_kind(b)==AvifKind::still) {
        auto image=decode_avif_for_display(b,&preview);
        accept(image,preview?"BASE_LAYER":"OK");
    } else if (has_jxl_signature(b)) {
        accept(JxlPlayback(b).image());
    } else if (has_apng_control(b)) {
        try{bool recovered=false;ApngPlayback player(decode_apng_for_display(b,recovered));accept(player.image(),recovered?"PARTIAL":"OK");}
        catch(const std::runtime_error&){accept(decode_apng_default(b),"POSTER");}
    } else if (has_png_signature(b)) {
        auto d=decode_png_for_display(b);
        accept(d.image,d.partial?"PARTIAL":d.embedded?"EMBEDDED":"OK");
    } else if (has_gif_signature(b)) {
        GifPlayback player(decode_gif_for_display(b,partial));
        accept(player.image(),partial?"PARTIAL":"OK");
    } else if (has_webp_signature(b)) {
        const auto d=parse_webp_for_display(b,true);
        if (d.animated) accept(WebpPlayback(prepare_webp_playback(b)).image(),d.partial?"PARTIAL":"OK");
        else {
            auto image=decode_webp_still_for_display(b,d.frames.front(),partial);
            accept(image,partial?"PARTIAL":"OK");
        }
    } else {
        auto image=decode_for_viewer(b,preview);
        accept(image,preview?"PREVIEW":"OK");
    }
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

void check_file(const fs::path& path, Result& r) {
    Source source(path);
    std::uint64_t n;
    source.length(n);
    if (!n) {r.error=r.thumb_error="EMPTY";return;}
    if (n>image_input_limit) r.error="INPUT_LIMIT";
    else try {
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
            // Keep a container hint even when the PDF page tree cannot be parsed.
            if (bytes.size()>=5 && Text(reinterpret_cast<const char*>(bytes.data()),5)=="%PDF-")
                r.format="PDF";
            else try {r.format=signature(bytes);} catch (...) {} // Failed inspection must never gate decoding.
            try {first_image(bytes,r);} catch (...) {r.error=failure();}
        }
    } catch (const std::bad_alloc&) {r.error="MEMORY_LIMIT";}
      catch (...) {r.error="READ_ERROR";}
    // Rewind the same handle after releasing the display raster. Retain the
    // shell's independent encoded byte limit and oversized RAW preview policy.
    try {
        source.rewind();
        auto t=decode_thumbnail_stream(source,256);
        if (r.format=="UNKNOWN") r.format=format_token(t.info.format);
        if (t.bitmap.width && t.bitmap.height && std::max(t.bitmap.width,t.bitmap.height)<=256)
            r.thumb="OK";
        else r.thumb_error="INVALID_OUTPUT";
    } catch (...) {r.thumb_error=failure();}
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
    else if (r.view=="FAILED") ++stats.failed;
    else ++stats.recovered;
    if (r.thumb!="OK") ++stats.thumbnail_failures;
    out<<"\r\n[Item "<<stats.files<<"]\r\nType hint: ";
    if (registered_ext.empty()) out<<"OTHER";
    else for (auto c : registered_ext) out<<static_cast<char>(c);
    out<<"\r\nDetected: "<<r.format<<"\r\n";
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
    if (r.error!="NONE") out<<"Viewer code: "<<r.error<<"\r\n";
    out<<"Thumbnail 256: "<<r.thumb<<"\r\n";
    if (r.thumb_error!="NONE") out<<"Thumbnail code: "<<r.thumb_error<<"\r\n";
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
        try {check_file(p,r);}
        catch (...) {r.error=r.thumb_error="READ_ERROR";}
        append(out,stats,r,hint);
        progress.processed=stats.files;
    }
};
} // namespace

Report scan(const std::vector<fs::path>& inputs, Progress& progress) {
    Scan s{progress,{},{}};
    s.out.imbue(std::locale::classic());
    s.out.exceptions(std::ios::badbit|std::ios::failbit);
    s.out<<"ClassicPhotoDiagnostic / report 2\r\nViewer core: ";
    for (auto c:version_text) if (c) s.out<<static_cast<char>(c);
    s.out<<"\r\nScope: first image and native thumbnail\r\n";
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
         <<"\r\nThumbnail failures: "<<r.thumbnail_failures<<"\r\nSkipped or inaccessible: "<<r.skipped
         <<"\r\nStopped early: "<<(r.stopped?"YES":"NO")<<"\r\n";
    r.text=std::move(s.out).str();
    return std::move(r);
}
} // namespace cpv::diagnostic
