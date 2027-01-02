#include "avc.hpp"
#include "vvc.hpp"
#include "scientific.hpp"
#include "scene.hpp"
#include "documents.hpp"
#include "layers.hpp"
#include "camera_package.hpp"
#include "extra_formats.hpp"
#include <cstring>
#include "j2k.hpp"
#include "jxr.hpp"
#include "professional.hpp"
#include "dng.hpp"
#include "raw.hpp"
#include "cr2.hpp"
#include "camera_raw.hpp"
#include "jxl.hpp"
#include "thumbnail_decode.hpp"
#include "thumbnail_rows.hpp"
#include "heif_parallel.hpp"
#include "thumbnail_admission.hpp"
#include "thumbnail_avif.hpp"
#include "jpeg.hpp"
#include "tiff.hpp"
#include "flat_raster.hpp"
#include "png.hpp"
#include "apng.hpp"
#include "gif_playback.hpp"
#include "gif_palette.hpp"
#include "asset_pack.hpp"
#include "webp_canvas.hpp"
#include "heif_alpha.hpp"
#include "hevc_substreams.hpp"
#include "heif_playback.hpp"
#include "avif_raster.hpp"
#include "avif_transform.hpp"
#include "bmff.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <map>
#include <optional>
#include <memory>
#include <set>
#include <utility>

namespace cpv {
namespace {
using View=std::span<const std::uint8_t>;
using U=std::uint64_t;
[[noreturn]] void invalid(const char* text){throw ThumbnailError(ThumbnailFailure::invalid,text);}
[[noreturn]] void budget(const char* text){throw ThumbnailError(ThumbnailFailure::budget,text);}
[[noreturn]] void unsupported(const char* text){throw ThumbnailError(ThumbnailFailure::unsupported,text);}
View at(View b,U offset,U size){
    if(offset>b.size()||size>b.size()-offset)invalid("Thumbnail header range");
    return b.subspan(static_cast<std::size_t>(offset),static_cast<std::size_t>(size));
}
U integer(View b,U offset,unsigned size,bool little){
    const auto field=at(b,offset,size);U value=0;
    for(unsigned i=0;i<size;++i)value=(value<<8)|field[little?size-1-i:i];
    return value;
}
unsigned u16(View b,U p,bool little){return static_cast<unsigned>(integer(b,p,2,little));}
std::uint32_t u32(View b,U p,bool little){return static_cast<std::uint32_t>(integer(b,p,4,little));}
bool starts(View b,std::initializer_list<std::uint8_t> signature){
    return b.size()>=signature.size()&&std::equal(signature.begin(),signature.end(),b.begin());
}
U geometry(U width,U height,U cap,const ThumbnailLimits& limits){
    if(!width||!height)invalid("Thumbnail zero source geometry");
    if(width>limits.source_axis||height>limits.source_axis||width>cap/height)
        budget("Thumbnail source geometry budget");
    return width*height;
}
void work(U& total,U add,const ThumbnailLimits& limits){
    if(add>limits.decode_work_pixels||total>limits.decode_work_pixels-add)
        budget("Thumbnail encoded work budget");
    total+=add;
}
struct Directory {
    struct Entry{unsigned type{};U count{},field{};};
    std::map<unsigned,Entry> entries;
    U offset{},next{};
};
// Metadata-only TIFF reader. It follows at most 16 image directories, never
// vendor-private pointers, and only reads values used for image selection.
class TiffHeader {
    View bytes_;unsigned field_,count_,entry_;U header_;std::uint32_t remaining_;
public:
    bool little{},big{};U first{};
    TiffHeader(View bytes,const ThumbnailLimits& limits):bytes_(bytes),remaining_(limits.metadata_entries){
        if(bytes.size()<8)invalid("Thumbnail TIFF header");
        little=bytes[0]=='I'&&bytes[1]=='I';
        if(!little&&!(bytes[0]=='M'&&bytes[1]=='M'))invalid("Thumbnail TIFF byte order");
        const auto magic=u16(bytes,2,little);big=magic==43;
        if(magic!=42&&!big)invalid("Thumbnail TIFF magic");
        if(big&&(u16(bytes,4,little)!=8||u16(bytes,6,little)))invalid("Thumbnail BigTIFF header");
        field_=big?8:4;count_=big?8:2;entry_=big?20:12;header_=big?16:8;
        first=integer(bytes,big?8:4,field_,little);
    }
    Directory directory(U offset,bool allow_empty=false,bool exif=false){
        // Embedded Exif offsets can be unaligned. integer() reads bytes individually.
        if(offset<header_||(!exif&&(offset&1)))invalid("Thumbnail TIFF directory offset");
        const auto count=integer(bytes_,offset,count_,little);
        if((!count&&!allow_empty)||count>remaining_)budget("Thumbnail TIFF entry budget");
        remaining_-=static_cast<std::uint32_t>(count);
        (void)at(bytes_,offset+count_,count*entry_+field_);
        Directory out;out.offset=offset;
        for(U i=0;i<count;++i){
            const U p=offset+count_+i*entry_;
            const unsigned tag=u16(bytes_,p,little);
            // The primary JPEG IFD contributes only orientation and its
            // next-directory pointer. Unrelated private tags can repeat.
            if(exif&&allow_empty&&tag!=274)continue;
            if(!out.entries.emplace(tag,Directory::Entry{u16(bytes_,p+2,little),
                integer(bytes_,p+4,field_,little),p+4+field_}).second)
                invalid("Thumbnail duplicate TIFF tag");
        }
        out.next=integer(bytes_,offset+count_+count*entry_,field_,little);
        return out;
    }
    U value(const Directory& directory,unsigned tag,U fallback,bool required=false,U index=0) const{
        const auto found=directory.entries.find(tag);
        if(found==directory.entries.end()){
            if(required)invalid("Thumbnail required TIFF tag");
            return fallback;
        }
        const auto& e=found->second;
        const unsigned size=e.type==3?2:(e.type==4||e.type==13||(tag==274&&e.type==9))?4:(big&&(e.type==16||e.type==18))?8:0;
        if(!size||!e.count||e.count>4096||index>=e.count)invalid("Thumbnail TIFF integer tag");
        if(tag!=330&&tag!=258&&tag!=339&&e.count!=1)invalid("Thumbnail TIFF scalar count");
        const U total=e.count*size;
        const U start=total<=field_?e.field:integer(bytes_,e.field,field_,little);
        (void)at(bytes_,start,total);
        return integer(bytes_,start+index*size,size,little);
    }
    unsigned orientation(const Directory& d) const{
        const U result=value(d,274,1);if(result<1||result>8)invalid("Thumbnail EXIF orientation");
        return static_cast<unsigned>(result);
    }
    View range(U start,U size) const{return at(bytes_,start,size);}
};
struct ExifInfo {unsigned orientation=1;View preview;unsigned preview_orientation=1;};
ExifInfo exif_info(View bytes,const ThumbnailLimits& limits,bool preview){
    TiffHeader reader(bytes,limits);if(reader.big)invalid("Thumbnail Exif BigTIFF");
    // A truncated optional IFD table cannot supply orientation or a
    // trustworthy preview. Still validate the independent JPEG scans.
    if(preview&&reader.first<=bytes.size()&&bytes.size()-reader.first>=2){
        const auto count=u16(bytes,reader.first,reader.little);
        if(count<=limits.metadata_entries&&bytes.size()-reader.first<6u+12u*count)return {};
    }
    const auto primary=reader.directory(reader.first,preview,true);
    // Some cameras use zero for unknown orientation. Discard the
    // optional preview too, as its transform can no longer be trusted.
    if(preview&&!reader.value(primary,274,1))return {};
    ExifInfo result;result.orientation=reader.orientation(primary);
    if(preview&&primary.next){
        // A bad optional preview does not invalidate an otherwise valid
        // primary image. It can never influence the primary orientation.
        try{
            if(primary.next==reader.first)invalid("Thumbnail Exif cycle");
            const auto thumb=reader.directory(primary.next);
            if(reader.value(thumb,259,0)==6&&reader.value(thumb,513,0)&&reader.value(thumb,514,0)){
                result.preview_orientation=reader.orientation(thumb);
                result.preview=reader.range(reader.value(thumb,513,0),reader.value(thumb,514,0));
            }
        }catch(const ThumbnailError&){result.preview={};}
    }
    return result;
}
struct JpegHeader {bool standalone{},lossless{},baseline{},progressive{};unsigned width{},height{},scans{},orientation=1,bands{};View preview;unsigned preview_orientation=1;};
JpegHeader jpeg_header(View bytes,const ThumbnailLimits& limits,bool standalone,bool dimensionsOnly=false){
    if(!starts(bytes,{255,216}))invalid("Thumbnail JPEG SOI");
    JpegHeaderGaps gaps;
    JpegHeader result;result.standalone=standalone;std::size_t p=2;bool have_exif=false,done=false;unsigned segments=0;
    while(p<bytes.size()){
        if(++segments>limits.metadata_entries)budget("Thumbnail JPEG marker budget");
        if(standalone && !result.scans && !gaps.align(bytes,p))invalid("Thumbnail JPEG marker");
        // A damaged standalone suffix cannot begin another scan here.
        // The display decoder decides whether a complete prefix exists.
        if(standalone&&result.scans&&bytes[p]!=255)break;
        if(bytes[p++]!=255)invalid("Thumbnail JPEG marker");
        while(p<bytes.size()&&bytes[p]==255)++p;
        if(p==bytes.size())invalid("Thumbnail JPEG marker end");
        const auto marker=bytes[p++];
        if(marker==0xd9){done=true;break;}
        // A second SOI, TEM or reserved marker ends the usable stream.
        // Our decoder stops at these markers and cannot enter another
        // scan. Likewise, it can retain a complete progressive pass if
        // the following DHT or SOS was interrupted. Leave validation to
        // the decoder, with all preceding scans charged as usual.
        if(standalone&&result.scans){
            if(marker==0xd8||marker<0xc0)break;
            if((marker==0xc4||marker==0xda||marker==0xfe||(marker>=0xe0&&marker<=0xef))&&
               (bytes.size()-p<2||u16(bytes,p,false)>bytes.size()-p))break;
        }
        if(standalone&&!result.scans&&marker==1)continue; // standalone JPEG TEM
        if(marker==0||marker==0xd8||marker==1||(marker>=0xd0&&marker<=0xd7))invalid("Thumbnail JPEG unexpected marker");
        const auto size=u16(bytes,p,false);
        if(!size&&standalone&&!result.scans&&marker==0xfe&&bytes.size()-p>=4&&bytes[p+2]==255){p+=2;continue;}
        if(size<2)invalid("Thumbnail JPEG segment length");
        const auto payload=at(bytes,p+2,size-2);p+=size;
        if(standalone&&marker==0xc3){
            if(result.width||payload.size()<6||(payload[5]!=1&&payload[5]!=3)||
               payload.size()!=6u+3u*payload[5])invalid("Thumbnail lossless JPEG frame");
            result.lossless=true;result.height=u16(payload,1,false);result.width=u16(payload,3,false);
        }else if(marker==0xc0||marker==0xc1||marker==0xc2||marker==0xc9||marker==0xca){
            if(result.width||payload.size()<6||(payload[0]!=8&&(payload[0]!=12||marker==0xc0)))invalid("Thumbnail JPEG frame");
            result.height=u16(payload,1,false);result.width=u16(payload,3,false);
            if(!result.height&&standalone&&marker<=0xc2)
                result.height=jpeg_scan_lines(bytes.subspan(p));
            result.baseline=marker==0xc0;
            result.progressive=standalone&&marker==0xc2&&payload[0]==8&&
                (payload[5]==1||payload[5]==3);
            if(dimensionsOnly&&result.width&&result.height)return result;
        }else if(marker>=0xc0&&marker<=0xcf&&marker!=0xc4&&marker!=0xc8&&marker!=0xcc){
            unsupported("Thumbnail JPEG coding mode");
        }else if(marker==0xe1&&standalone&&starts(payload,{'E','x','i','f',0,0})){
            // Keep the first usable metadata block. Some cameras split APP1.
            if(have_exif||payload.size()<14||(!starts(payload.subspan(6),{'I','I'})&&
                                                !starts(payload.subspan(6),{'M','M'})))continue;
            have_exif=true;
            const auto exif=exif_info(payload.subspan(6),limits,true);
            result.orientation=exif.orientation;result.preview=exif.preview;
            result.preview_orientation=exif.preview_orientation;
        }
        if(marker==0xda){
            if(!result.width||++result.scans>512)invalid("Thumbnail JPEG scan count");
            // A progressive DC or narrow refinement pass touches only part
            // of each block. Always charge at least 1/8 block for traversal.
            unsigned cost=64;
            if(result.progressive&&payload.size()>=6&&payload.size()==4u+2u*payload[0]){
                const unsigned lo=payload[payload.size()-3],hi=payload[payload.size()-2];
                if(lo<=hi&&hi<64)cost=std::max(8u,hi-lo+1);
            }
            result.bands+=cost;
            while(p<bytes.size()){
                auto mark=static_cast<const std::uint8_t*>(std::memchr(bytes.data()+p,255,bytes.size()-p));
                if(!mark){p=bytes.size();break;}
                p=std::size_t(mark-bytes.data());
                const auto start=p++;
                while(p<bytes.size()&&bytes[p]==255)++p;
                if(p==bytes.size()){
                    if(standalone)break;
                    invalid("Thumbnail JPEG entropy end");
                }
                if(bytes[p]==0||(bytes[p]>=0xd0&&bytes[p]<=0xd7)){++p;continue;}
                p=start;break;
            }
        }
    }
    if((!done&&!standalone)||!result.width||!result.height||!result.scans)invalid("Thumbnail incomplete JPEG");
    return result;
}
unsigned reduction(unsigned width,unsigned height,unsigned edge){
    unsigned result=1;
    for(unsigned candidate:{2u,4u,8u})if((std::max(width,height)+candidate-1)/candidate>=edge)result=candidate;
    return result;
}
bool suitable(unsigned width,unsigned height,unsigned orientation,unsigned source_width,unsigned source_height,
    unsigned source_orientation,unsigned edge){
    if(orientation>=5)std::swap(width,height);
    if(source_orientation>=5)std::swap(source_width,source_height);
    if(std::max(width,height)<std::min(edge,std::max(source_width,source_height)))return false;
    const U a=U(width)*source_height,b=U(height)*source_width;
    // Permit only the one-pixel aspect-rounding error of an uncropped preview.
    return a>b?a-b<=std::max(source_width,source_height):b-a<=std::max(source_width,source_height);
}
Image jpeg_image(View bytes,const JpegHeader& header,unsigned edge,const ThumbnailLimits& limits,
    ThumbnailDecodeInfo& info,bool allow_preview){
    const bool large=header.standalone&&((header.baseline&&header.scans==1)||header.progressive)&&
        limits.jpeg_coded_pixels==ThumbnailLimits{}.jpeg_coded_pixels;
    const auto count=geometry(header.width,header.height,large?limits.decode_work_pixels:limits.jpeg_coded_pixels,limits);
    View selected=bytes;auto chosen=header;
    if(allow_preview&&!header.preview.empty()){
        try{
            auto candidate=jpeg_header(header.preview,limits,false);
            candidate.orientation=header.preview_orientation;
            if(suitable(candidate.width,candidate.height,candidate.orientation,header.width,header.height,header.orientation,edge)){
                (void)geometry(candidate.width,candidate.height,limits.source_pixels,limits);
                chosen=candidate;selected=header.preview;info.path="jpeg-exif-preview";
            }
        }catch(const ThumbnailError&){}
    }
    (void)count;
    info.jpeg_denominator=chosen.lossless?1:reduction(chosen.width,chosen.height,edge);
    (void)geometry((chosen.width+info.jpeg_denominator-1)/info.jpeg_denominator,
        (chosen.height+info.jpeg_denominator-1)/info.jpeg_denominator,limits.source_pixels,limits);
    const auto pixels=U(chosen.width)*chosen.height;
    const bool spectral=chosen.progressive&&limits.decode_work_pixels==ThumbnailLimits{}.decode_work_pixels;
    const U charged=spectral?(pixels*std::max(64u,chosen.bands)+63)/64:pixels*chosen.scans;
    if(charged>limits.decode_work_pixels)budget("Thumbnail JPEG scan work budget");
    work(info.admitted_work_pixels,charged,limits);
    info.orientation=chosen.orientation;
    if(info.path.empty())info.path=info.jpeg_denominator==1?"jpeg-native":"jpeg-reduced-idct";
    if(chosen.standalone){
        auto result=decode_jpeg_for_display(selected,info.jpeg_denominator);
        if(chosen.lossless)info.path="jpeg-lossless";
        if(result.partial)info.path="jpeg-partial";
        return std::move(result.image);
    }
    try{return decode_jpeg_reduced(selected,info.jpeg_denominator);}
    catch(const std::runtime_error&){
        // An intact IFD1 header can still contain a damaged scan. Retry
        // the primary once, charging both attempts to the same work limit.
        if(!allow_preview||selected.data()==bytes.data())throw;
        info.path={};
        return jpeg_image(bytes,header,edge,limits,info,false);
    }
}
// Insta360 stores a larger 2:1 picture in consecutive APP2 segments.
// Only join the segments immediately after Exif in a confirmed INSP.
// A bad or undersized preview falls through to the ordinary JPEG reader.
constexpr std::size_t inspPrefix=1024*1024;
std::optional<DecodedThumbnail> insp_preview(View prefix,unsigned edge,
        const ThumbnailLimits& limits,ThumbnailCancellation cancel){
    if(prefix.size()<12||!starts(prefix,{255,216,255,225})||!starts(prefix.subspan(6),{'E','x','i','f',0,0}))return {};
    auto main=jpeg_header(prefix,limits,true,true);
    if(!main.baseline||main.width!=2*main.height)return {};
    (void)geometry(main.width,main.height,limits.jpeg_coded_pixels==ThumbnailLimits{}.jpeg_coded_pixels
        ?limits.decode_work_pixels:limits.jpeg_coded_pixels,limits);
    auto select=[&](View encoded,unsigned orientation,std::string_view path)->std::optional<DecodedThumbnail>{
        auto preview=jpeg_header(encoded,limits,false);
        if(!suitable(preview.width,preview.height,orientation,main.width,main.height,main.orientation,edge))return {};
        (void)geometry(preview.width,preview.height,limits.source_pixels,limits);
        ThumbnailDecodeInfo info;
        info.format="JPEG";info.path=path;info.source_width=main.width;info.source_height=main.height;
        preview.orientation=orientation;
        cancel.check();
        auto image=jpeg_image(encoded,preview,edge,limits,info,false);
        info.decoded_width=image.width;info.decoded_height=image.height;
        cancel.check();
        return DecodedThumbnail{finish_thumbnail(std::move(image),edge,orientation,limits,cancel),info};
    };
    if(!main.preview.empty())
        if(auto result=select(main.preview,main.preview_orientation,"jpeg-exif-preview"))return result;
    std::size_t pos=4+u16(prefix,4,false);
    std::vector<std::uint8_t> joined;
    while(pos+4<=prefix.size()&&prefix[pos]==255&&prefix[pos+1]==0xe2){
        const auto size=u16(prefix,pos+2,false);
        if(size<=2||size+2>prefix.size()-pos)return {};
        auto part=prefix.subspan(pos+4,size-2);
        if(joined.empty()&&!starts(part,{255,216}))return {};
        joined.insert(joined.end(),part.begin(),part.end());
        pos+=2+size;
    }
    if(joined.size()<4||!starts(View(joined).last(2),{255,217}))return {};
    return select(joined,main.orientation,"jpeg-insp-preview");
}
DecodedThumbnail tiff_image(TiffInput input,unsigned edge,const ThumbnailLimits& limits,ThumbnailCancellation cancel){
    const auto pages=tiff_pages(input,true,limits.metadata_entries);
    const auto& page=pages.front();
    const auto main=page.full;
    ThumbnailDecodeInfo info;
    info.format="TIFF";info.source_width=main.width;info.source_height=main.height;
    auto level=tiff_level(page,edge);
    if(input.contiguousOnly){
        const auto axis=std::max(main.width,main.height);
        if(!axis||axis>65536||U(main.width)*main.height>(1ull<<30))budget("Large TIFF dimensions");
        auto scale=[&](unsigned n){return unsigned(std::max<U>(1,(U(n)*edge+axis/2)/axis));};
        const auto tw=scale(main.width),th=scale(main.height);
        auto im=decode_tiff_region(input,main.offset,{0,0,main.width,main.height,tw,th,true});
        cancel.check();
        info.path="streamed-tiff";info.decoded_width=tw;info.decoded_height=th;
        info.admitted_work_pixels=U(main.width)*main.height;
        return {{tw,th,std::move(im.pixels),false},info};
    }
    // Only the sparse decoder may exceed the normal source-pixel budget.
    // Respect every caller-supplied tighter bound and never request a
    // full-resolution surface for these originals.
    constexpr ThumbnailLimits defaults{};
    if(level.offset==main.offset&&U(main.width)*main.height>defaults.jpeg_coded_pixels&&
       limits.jpeg_coded_pixels==defaults.jpeg_coded_pixels&&limits.source_pixels==defaults.source_pixels&&
       limits.resize_taps==defaults.resize_taps&&limits.decode_work_pixels==defaults.decode_work_pixels&&
       std::max(main.width,main.height)<=std::min(limits.source_axis,65536u)&&
       main.orientation==1&&tiff_coding(input).compression==5){
        const auto axis=std::max(main.width,main.height);
        auto scale=[&](unsigned n){return unsigned(std::max<U>(1,(U(n)*edge+axis/2)/axis));};
        const auto tw=scale(main.width),th=scale(main.height);
        cancel.check();
        auto im=decode_tiff_region(input,main.offset,{0,0,main.width,main.height,tw,th,true});
        cancel.check();
        info.path="sparse-lzw-tiff";info.decoded_width=tw;info.decoded_height=th;
        info.admitted_work_pixels=U(tw)*th;
        const bool alpha=has_transparency(im);
        return {{tw,th,std::move(im.pixels),alpha},info};
    }
    if(level.offset==main.offset||limits.jpeg_coded_pixels!=ThumbnailLimits{}.jpeg_coded_pixels)
        (void)geometry(main.width,main.height,limits.jpeg_coded_pixels,limits);
    for(;;){
        cancel.check();
        const auto pixels=geometry(level.width,level.height,limits.jpeg_coded_pixels,limits);
        work(info.admitted_work_pixels,pixels,limits);
        info.path=level.offset==main.offset?"tiff-native":"tiff-reduced-ifd";
        const unsigned w=level.orientation>=5?level.height:level.width,h=level.orientation>=5?level.width:level.height;
        info.decoded_width=w;info.decoded_height=h;
        try{
            if(pixels>limits.source_pixels){
                if(limits.source_pixels!=ThumbnailLimits{}.source_pixels||pixels>limits.resize_taps)
                    budget("Thumbnail source geometry budget");
                const auto axis=std::max(w,h);
                auto scale=[&](unsigned n){return static_cast<unsigned>(std::max<U>(1,(U(n)*edge+axis/2)/axis));};
                const auto tw=scale(w),th=scale(h);
                auto im=decode_tiff_region(input,level.offset,{0,0,w,h,tw,th,true});
                cancel.check();
                bool transparent=has_transparency(im);
                return {{tw,th,std::move(im.pixels),transparent},info};
            }
            auto im=decode_tiff_region(input,level.offset);
            return {finish_thumbnail(std::move(im),edge,1,limits,cancel),info};
        }catch(const ThumbnailError&){throw;}
        catch(const std::runtime_error&){
            if(level.offset==main.offset){
                if(pixels>limits.source_pixels)throw;
                cancel.check();
                auto im=recover_tiff_rows(input,main.offset);
                info.path="tiff-partial";info.decoded_height=im.height;
                return {finish_thumbnail(std::move(im),edge,1,limits,cancel),info};
            }
            level=main; // An optional damaged overview must not hide the master.
        }
    }
}
std::size_t gif_first_end(View bytes,const ThumbnailLimits& limits,ThumbnailDecodeInfo& info){
    unsigned w=u16(bytes,6,true),h=u16(bytes,8,true);
    if(U(w)*h>pack::limit/4)invalid("GIF logical screen exceeds canvas");
    geometry(w,h,limits.source_pixels,limits);
    (void)at(bytes,0,13);std::size_t p=13;
    if(bytes[10]&128)p+=3u*(2u<<(bytes[10]&7));
    (void)at(bytes,0,p);
    const auto header=bytes.first(p);
    unsigned frames=0,blocks=0,data_blocks=0;std::size_t first=0;bool trailer=false;
    auto subblocks=[&](bool pixels){
        // An application extension (e.g. XMP) can span many packets.
        if(!pixels&&++blocks>limits.metadata_entries)budget("Thumbnail GIF extension budget");
        for(;;){
            if(++data_blocks>524288)budget("Thumbnail GIF block budget");
            const auto count=at(bytes,p++,1)[0];if(!count)break;
            (void)at(bytes,p,count);p+=count;
        }
    };
    while(p<bytes.size()){
        const auto marker=bytes[p++];
        if(marker=='G'&&frames){
            const auto copy=at(bytes,p-1,header.size());
            if(!std::equal(copy.begin(),copy.end(),header.begin()))invalid("Thumbnail GIF repeated screen");
            p+=header.size()-1;
            if(++blocks>limits.metadata_entries)budget("Thumbnail GIF screen budget");
            continue;
        }
        if(marker==0x3b){trailer=true;break;}
        if(marker==0x21){(void)at(bytes,p++,1);subblocks(false);continue;}
        if(marker!=0x2c)invalid("Thumbnail GIF block marker");
        if(++frames>limits.indexed_frames)budget("Thumbnail GIF frame budget");
        const auto d=at(bytes,p,9);p+=9;
        const unsigned x=u16(d,0,true),y=u16(d,2,true),fw=u16(d,4,true),fh=u16(d,6,true);
        if(!fw||!fh||x+fw>65535||y+fh>65535||U(fw)*fh>pack::limit/4)invalid("Thumbnail GIF rectangle");
        w=std::max(w,x+fw);h=std::max(h,y+fh);
        if(d[8]&128){const auto size=3u*(2u<<(d[8]&7));(void)at(bytes,p,size);p+=size;}
        (void)at(bytes,p++,1);subblocks(true);
        if(!first){first=p;work(info.admitted_work_pixels,U(fw)*fh,limits);}
    }
    if(!trailer||p!=bytes.size()||!first)invalid("Thumbnail GIF trailer");
    info.source_width=w;info.source_height=h;
    work(info.admitted_work_pixels,geometry(w,h,limits.source_pixels,limits),limits);
    return first;
}
void bmff_budget(const HeifTyped& typed,std::uint32_t selected,const ThumbnailLimits& limits,ThumbnailDecodeInfo& info,bool reduce=false){
    if(typed.graph.items.items.size()>limits.metadata_entries||typed.graph.associations.size()>limits.metadata_entries)
        budget("Thumbnail BMFF metadata budget");
    std::map<std::uint32_t,HeifSpatial> sizes;
    for(const auto& association:typed.graph.associations){
        if(!association.property_index)continue;
        if(association.property_index>typed.values.size())invalid("Thumbnail BMFF property index");
        if(const auto* spatial=std::get_if<HeifSpatial>(&typed.values[association.property_index-1])){
            if(!sizes.emplace(association.item_id,*spatial).second)invalid("Thumbnail duplicate BMFF spatial property");
            if(association.item_id==typed.graph.items.primary_id){
                info.source_width=spatial->width;info.source_height=spatial->height;
            }
        }
    }
    std::size_t references=0;
    for(const auto& reference:typed.graph.references){
        if(reference.to.size()>limits.metadata_entries-references)budget("Thumbnail BMFF reference budget");
        references+=reference.to.size();
    }
    // Traverse only selected native image/opacity/tile dependencies. Charging
    // every occurrence also bounds repeated grid tiles; unselected full-size
    // masters do not defeat the purpose of an embedded thumbnail.
    std::vector<std::pair<std::uint32_t,unsigned>> pending{{selected,0}};
    for(std::size_t index=0;index<pending.size();++index){
        const auto [id,depth]=pending[index];
        if(depth>2||pending.size()>limits.metadata_entries)budget("Thumbnail BMFF graph work budget");
        const auto found=sizes.find(id);if(found==sizes.end())invalid("Thumbnail BMFF selected geometry");
        work(info.admitted_work_pixels,geometry(found->second.width,found->second.height,reduce&&!depth?limits.jpeg_coded_pixels:limits.source_pixels,limits),limits);
        for(const auto& reference:typed.graph.references){
            if(reference.type==fourcc('d','i','m','g')&&reference.from==id)
                for(auto child:reference.to)pending.emplace_back(child,depth+1);
            if(reference.type==fourcc('a','u','x','l')&&std::find(reference.to.begin(),reference.to.end(),id)!=reference.to.end())
                pending.emplace_back(reference.from,depth+1);
        }
    }
    if(!info.source_width)invalid("Thumbnail missing primary geometry");
}
HeifSpatial transformed_size(const HeifDirectProperties& properties){
    std::vector<HeifValue> transforms;transforms.reserve(properties.transforms.size());
    for(const auto* value:properties.transforms)transforms.push_back(*value);
    const auto size=validate_avif_transforms(properties.spatial->width,properties.spatial->height,transforms);
    return {size.width,size.height};
}
std::uint32_t heif_thumbnail(std::span<const std::uint8_t> bytes,const HeifTyped& typed,unsigned edge,const ThumbnailLimits& limits){
    const auto primary=typed.graph.items.primary_id;
    const auto* master=typed.graph.items.find(primary);
    if(!master)invalid("Thumbnail HEIF primary");
    const auto main=select_heif_image_properties(typed,primary,master->type==fourcc('g','r','i','d')||master->type==fourcc('i','o','v','l'));
    // A large grid may have its own small, independently bounded thmb.
    // Only allow its metadata here. Never admit the giant master itself.
    const auto cap=master->type==fourcc('g','r','i','d')&&limits.jpeg_coded_pixels==ThumbnailLimits{}.jpeg_coded_pixels
        ?limits.decode_work_pixels:limits.jpeg_coded_pixels;
    (void)geometry(main.spatial->width,main.spatial->height,cap,limits);

    const bool master_alpha=select_heif_alpha(typed,primary,bytes)!=0;
    U selected_pixels=U(main.spatial->width)*main.spatial->height;std::uint32_t selected=primary;
    const bool huge=selected_pixels>limits.jpeg_coded_pixels;
    const bool oversized=selected_pixels>limits.source_pixels;
    std::uint32_t fallback=primary;
    unsigned fallback_edge=0;
    for(const auto& relation:typed.graph.references){
        // ISO HEIF thmb points from the thumbnail to the master image.
        if(relation.type!=fourcc('t','h','m','b')||relation.from==primary||
           relation.to!=std::vector<std::uint32_t>{primary})continue;
        const auto id=relation.from;const auto* item=typed.graph.items.find(id);
        if(!item||!item->located||item->type!=fourcc('h','v','c','1'))continue;
        try{
            const auto props=select_heif_image_properties(typed,id,false);
            const U count=geometry(props.spatial->width,props.spatial->height,limits.source_pixels,limits);
            if(count>=selected_pixels)continue;
            const auto alpha=select_heif_alpha(typed,id);
            if((alpha!=0)!=master_alpha)continue;
            auto display=*main.spatial;
            if(!huge)display=transformed_size(main);
            else for(auto v:main.transforms){
                if(auto r=std::get_if<HeifRotation>(v)){
                    if(r->quarter_turns_ccw&1)std::swap(display.width,display.height);
                }else if(!std::holds_alternative<HeifMirror>(*v))unsupported("HEIF preview crop");
            }
            const auto size=transformed_size(props);
            // Explorer requests a maximum size. If the primary exceeds
            // the shell budget, keep the largest near-size preview as a
            // fallback (e.g. a 416px iPhone preview for a 512px request).
            const auto span=std::max(size.width,size.height);
            const bool smaller=span<edge;
            if(smaller&&(!oversized||span<=fallback_edge||(huge?2*span<edge:4*span<3*edge)))continue;
            if(!suitable(size.width,size.height,1,display.width,display.height,1,std::min(edge,span))){
                // Chroma-aligned camera previews can round by two pixels (four for 4:2:2).
                const auto a=U(size.width)*display.height,b=U(size.height)*display.width;
                if(!oversized||span<edge||std::max(a,b)-std::min(a,b)>(props.config->chroma_format==2?4ULL:2ULL)*std::max(display.width,display.height))continue;
            }
            unsigned links=0;
            for(const auto& reference:typed.graph.references){
                const bool touches=reference.from==id||reference.from==alpha||
                    std::find(reference.to.begin(),reference.to.end(),id)!=reference.to.end()||
                    (alpha&&std::find(reference.to.begin(),reference.to.end(),alpha)!=reference.to.end());
                if(!touches)continue;
                if(reference.type==fourcc('t','h','m','b')&&reference.from==id&&reference.to==std::vector<std::uint32_t>{primary}){++links;continue;}
                if(alpha&&reference.type==fourcc('a','u','x','l')&&reference.from==alpha&&reference.to==std::vector<std::uint32_t>{id})continue;
                if(reference.type==fourcc('c','d','s','c')&&reference.from!=id&&reference.from!=alpha){
                    const auto* metadata=typed.graph.items.find(reference.from);
                    if(metadata&&(metadata->type==fourcc('E','x','i','f')||metadata->type==fourcc('m','i','m','e')))continue;
                }
                unsupported("Thumbnail HEIF preview dependency scope");
            }
            if(links!=1)continue;
            // Native selected-item decoding retains its own hvcC/SPS, color,
            // auxiliary opacity and ordered transform checks. No properties
            // are inherited or removed from the supplied immutable graph.
            if(smaller){fallback=id;fallback_edge=span;}
            else{selected=id;selected_pixels=count;}
        }catch(const std::runtime_error&){ /* Ignore an unusable optional preview. */ }
    }
    if(selected==primary&&fallback==primary&&selected_pixels>limits.jpeg_coded_pixels)
        budget("HEIF master without bounded preview");
    return selected==primary?fallback:selected;
}
// Large opaque phone photos without a linked preview. Keep the normal
// raster limit on every dependency. Only the native 4:2:0 planes of the
// selected master may exceed it, never the shell's BGRA working surface.
bool large_heif(const HeifTyped& h,std::uint32_t id,const ThumbnailLimits& limits,View bytes){
    if(id!=h.graph.items.primary_id||limits.source_pixels!=ThumbnailLimits{}.source_pixels)return false;
    const auto type=h.graph.items.find(id)->type;
    const bool grid=type==fourcc('g','r','i','d');
    if(!grid&&type!=fourcc('h','v','c','1'))return false; // overlays require composition first
    auto p=select_heif_image_properties(h,id,grid);
    auto w=p.spatial->width,y=p.spatial->height;
    if(U(w)*y<=limits.source_pixels||U(w)*y>48u*1024*1024||
        select_heif_alpha(h,id,bytes))return false;
    (void)take_heif_window(w,y,p);
    // Do not turn a rejected thumbnail relationship into expensive work
    // on the primary. A compact grid that repeats a tile is also ineligible
    // for this exception to the normal shell raster limit.
    for(const auto& link:h.graph.references){
        if(link.type==fourcc('t','h','m','b')&&
           (link.from==id||std::ranges::find(link.to,id)!=link.to.end()))return false;
        if(grid&&link.from==id&&link.type==fourcc('d','i','m','g')){
            if(link.to.size()>limits.metadata_entries)return false;
            auto tiles=link.to;
            std::sort(tiles.begin(),tiles.end());
            if(std::adjacent_find(tiles.begin(),tiles.end())!=tiles.end())return false;
        }
    }
    return true;
}
struct PreviewWorkers {
    ThumbnailPermit spare;
    unsigned count=1;
#if defined(__APPLE__) && defined(CPV_ARM64)
    ThumbnailPermit second;
#endif
    PreviewWorkers(ThumbnailAdmission* host,bool large){
        if(host && large)spare=host->try_acquire_spare();
        if(host && !spare)return;
        count=2;
#if defined(__APPLE__) && defined(CPV_ARM64)
        // Quick Look's calling thread does not occupy a COM slot. Borrow
        // up to two idle helper slots, subject to the global CPU lane cap.
        if(host)second=host->try_acquire_spare();
        if(second)count=3;
        // In-process requests without a shell queue can use the same
        // physical-core budget as a photo. DecodeLanes still arbitrates
        // simultaneous and nested tile jobs across the entire module.
        if(!host)count=std::min(4u,arm_decode_capacity());
#endif
    }
};
Image reduced_heif(View bytes,const HeifTyped& h,std::uint32_t id,unsigned workers,
                   unsigned edge,const ThumbnailLimits& limits,ThumbnailCancellation cancel,ThumbnailDecodeInfo& info){
    auto convert=[&](HeifDirectProperties p,const HevcVisiblePicture& pic,HevcColorConfig color){
        const auto w=pic.planes[0].width,hgt=pic.planes[0].height;
        const auto box=take_heif_window(w,hgt,p);
        if(w%4||hgt%4||p.icc||box.width!=w||box.height!=hgt){
            // Preserve every fractional edge and apply ICC before reduction.
            // Only rotation and mirroring commute with this area filter.
            info.path="heif-strips";
            ThumbnailRows rows(box.width,box.height,edge,limits,cancel,false,true);
            unsigned y=0;
            render_heif_srgb_strips(pic,color,bytes,p.icc,workers,[&](const Image& band){
                cancel.check();
                unsigned first=std::max(y,box.y),last=std::min(y+band.height,box.y+box.height);
                if(first<last)rows.batch<4,false>(View(band.pixels).subspan(4ull*((first-y)*w+box.x)),4u*w,last-first);
                y+=band.height;
            });
            auto t=rows.finish();
            return apply_heif_transforms({t.width,t.height,std::move(t.pixels)},p);
        }
        color.display=true;
        return apply_heif_transforms(hevc_to_bgra(pic,color,workers,4),p);
    };
    if(h.graph.items.find(id)->type==fourcc('g','r','i','d')){
        const auto plan=select_heif_grid(bytes,h,id);
        for(auto tile:plan.tiles){
            auto p=select_heif_image_properties(h,tile,false);
            if(p.config->chroma_format>1)budget("Thumbnail grid chroma");
        }
        auto v=decode_heif_grid_samples(bytes,h,plan,false,workers);
        return convert(plan.properties,v.picture,v.color);
    }
    auto p=select_heif_direct(h,id);
    auto coded=parse_hevc_picture(bytes,*h.graph.items.find(id),*p.config);
    auto& s=coded.sps.core.prefix;
    validate_heif_direct_geometry(p,s);
    if(!hevc_intra_supported(coded)||s.chroma>1||U(s.width)*s.height>48u*1024*1024)
        budget("Thumbnail large HEVC scope");
    return convert(p,reconstruct_hevc_visible(coded),resolve_heif_color(coded.sps.vui,p.nclx));
}
} // namespace
DecodedThumbnail decode_thumbnail(View bytes,std::uint32_t requested_edge,const ThumbnailLimits& limits,
    ThumbnailCancellation cancellation,ThumbnailAdmission* host,Image* reusableSource,AnimationRows* reusableRows){
    if(reusableRows)*reusableRows={};
    if(reusableSource)*reusableSource={};
    cancellation.check();
    if(!requested_edge)invalid("Thumbnail requested edge is zero");
    if(!limits.output_edge||limits.output_edge>1024||!limits.source_axis||limits.source_axis>65536||
       !limits.source_pixels||limits.source_pixels>16ULL*1024*1024||!limits.jpeg_coded_pixels||
       limits.jpeg_coded_pixels>64ULL*1024*1024||!limits.decode_work_pixels||
       limits.decode_work_pixels>256ULL*1024*1024||!limits.metadata_entries||
       limits.metadata_entries>4096||!limits.indexed_frames||limits.indexed_frames>4096||!limits.frames||limits.frames>4096)
        budget("Thumbnail invalid admission configuration");
    if(bytes.empty())invalid("Thumbnail empty input");
    if(bytes.size()>limits.input_bytes||limits.input_bytes>64ULL*1024*1024)
        budget("Thumbnail encoded input budget");
    const auto edge=std::min(requested_edge,limits.output_edge);
    ThumbnailDecodeInfo info;Image image;
    // Integral area weights carry across bands without an intermediate
    // rounding step. Commit only after every contributing group succeeded.
    std::unique_ptr<ThumbnailRows> bandRows;
    auto consume=[&](const Image& band,unsigned fullHeight){
        cancellation.check();
        if(!bandRows){
            info.decoded_width=band.width;info.decoded_height=fullHeight;
            bandRows=std::make_unique<ThumbnailRows>(band.width,fullHeight,edge,limits,cancellation);
        }
        if(info.decoded_width!=band.width||info.decoded_height!=fullHeight)
            invalid("Thumbnail strip geometry");
        bandRows->batch<4,false>(band.pixels,4ull*band.width,band.height);
    };
    auto compact_poster=[&]{
        const U count=U(info.source_width)*info.source_height;
        return !decode_policy.scalar&&info.orientation==1&&count>=131072&&count<=(8u<<20)&&
               std::max(info.source_width,info.source_height)>edge;
    };
    auto reduce_poster=[&](AnimationRows& packed)->DecodedThumbnail{
        ThumbnailRows rows(packed.width(),packed.height(),edge,limits,cancellation);
        rows.poster(packed);
        info.decoded_width=packed.width();info.decoded_height=packed.height();
        auto bitmap=rows.finish();
        if(reusableRows&&packed.storage()<=(4u<<20)&&
           bytes.size()+packed.storage()+bitmap.pixels.capacity()<=(16u<<20))
            *reusableRows=std::move(packed);
        return {std::move(bitmap),info};
    };
    if(starts(bytes,{'P','K',3,4})){
        layers::Archive zip{TiffInput(bytes)};
        layers::CameraPackage package(zip);
        if(!package.member.empty()){
            if(package.entry.size>limits.input_bytes)budget("Thumbnail EIP member budget");
            auto raw=package.original(zip);
            // original() accepts only matching standalone camera signatures.
            if(package.extension=="IIQ"){
                try{
                    auto result=tiff_image(raw,edge,limits,cancellation);
                    result.info.format="EIP";
                    return result;
                }catch(const std::runtime_error&){cancellation.check();}
            }
            auto result=decode_thumbnail(raw,requested_edge,limits,cancellation,host);
            result.info.format="EIP";
            return result;
        }
    }
    if(alternative_raster(bytes)){
        auto d=extra_info(bytes);
        info.format=d.format;info.path="native-raster";
        info.source_width=d.width;info.source_height=d.height;
        // JPX can use wavelet reduction just like a direct J2K stream.
        // Charge the coded dimensions and enforce the output limit below.
        const auto cap=d.format=="JPX"?limits.jpeg_coded_pixels:limits.source_pixels;
        work(info.admitted_work_pixels,geometry(d.width,d.height,cap,limits),limits);
        cancellation.check();image=decode_extra(bytes,edge);
        (void)geometry(image.width,image.height,limits.source_pixels,limits);
    }else if(starts(bytes,{255,216})){
        if(has_insta360_trailer(bytes))try{
            if(auto result=insp_preview(bytes.first(std::min(bytes.size(),inspPrefix)),edge,limits,cancellation))
                return std::move(*result);
        }catch(const std::runtime_error&){cancellation.check();}
        const bool pi=!camera_signature(bytes).empty();
        if(pi)bytes=camera_info(bytes).preview;
        info.format=pi?"RAW":"JPEG";const auto header=jpeg_header(bytes,limits,true);
        info.source_width=header.width;info.source_height=header.height;
        cancellation.check();image=jpeg_image(bytes,header,edge,limits,info,true);
    }else if(science::nd_stack(bytes)){
        auto volume=science::parse(TiffInput(bytes));
        info.format="ND2";info.path="scientific-plane";
        info.source_width=volume.info.width;info.source_height=volume.info.height;
        work(info.admitted_work_pixels,geometry(info.source_width,info.source_height,limits.jpeg_coded_pixels,limits),limits);
        cancellation.check();image=volume.poster(edge);
    }else if(has_j2k_signature(bytes)){
        info.format="JPEG 2000";info.path="j2k-wavelet";
        bool partial=false;
        const auto header=j2k_info(bytes,&partial);
        info.source_width=header.width;info.source_height=header.height;
        work(info.admitted_work_pixels,geometry(header.width,header.height,limits.jpeg_coded_pixels,limits),limits);
        cancellation.check();image=decode_j2k(bytes,edge,&partial);
        if(partial)info.path="j2k-partial";
    }else if(has_jxl_signature(bytes)){
        JxlInfo j;bool preview=false;
        std::vector<int> gray;
        const OpaqueBands sink=std::ref(consume);
        image=jxl_thumbnail(bytes,edge,limits.source_axis,std::min(limits.source_pixels,limits.decode_work_pixels),
                            limits.frames,j,preview,gray,std::min(limits.jpeg_coded_pixels,limits.decode_work_pixels),
                            decode_policy.scalar?nullptr:&sink);
        info.format="JPEG XL";info.path=preview?"jxl-preview":"jxl-native";
        info.source_width=j.width;info.source_height=j.height;
        work(info.admitted_work_pixels,j.work,limits);
        cancellation.check();
        // A later edge may need a different embedded preview. Only retain
        // a complete still with no alternate representation, at most 12 MiB.
        if(reusableSource&&!preview&&!j.animated&&!j.previewW&&!j.previewH&&
           !bandRows&&!image.pixels.empty()&&image.pixels.capacity()<=(12u<<20)&&
           std::max(image.width,image.height)>edge){
            info.decoded_width=image.width;info.decoded_height=image.height;
            auto bitmap=make_thumbnail(image,edge,1,limits,cancellation);
            if(bytes.size()+image.pixels.capacity()+bitmap.pixels.capacity()<=(16u<<20))
                *reusableSource=std::move(image);
            return {std::move(bitmap),info};
        }
        if(!gray.empty()){
            info.decoded_width=j.width;info.decoded_height=j.height;
            ThumbnailRows rows(j.width,j.height,edge,limits,cancellation,false,true);
            std::vector<std::uint8_t> rgb(3*j.width);
            for(unsigned y=0;y<j.height;++y){
                const auto* src=gray.data()+std::size_t(y)*j.width;
                for(unsigned x=0;x<j.width;++x)
                    rgb[3*x]=rgb[3*x+1]=rgb[3*x+2]=std::uint8_t(std::clamp(src[x],0,255));
                rows.append<3,false>(rgb);
            }
            return {rows.finish(),info};
        }
    }else if(starts(bytes,{'B','M'})||starts(bytes,{'B','A'})){
        info.format="BMP";info.path="bmp-native";
        if(bytes.size()<28)invalid("Thumbnail BMP header");
        auto header=bytes.subspan(bytes[1]=='A'?14:0);
        const auto dib=u32(header,14,true);
        U w=0,h=0;
        if(dib==12){w=u16(header,18,true);h=u16(header,20,true);}
        else{
            const auto sw=std::bit_cast<std::int32_t>(u32(header,18,true));
            const auto sh=std::bit_cast<std::int32_t>(u32(header,22,true));
            if(sw<=0||!sh)invalid("Thumbnail BMP geometry");
            w=static_cast<U>(sw);h=static_cast<U>(sh<0?-std::int64_t(sh):sh);
        }
        work(info.admitted_work_pixels,geometry(w,h,limits.source_pixels,limits),limits);
        info.source_width=static_cast<unsigned>(w);info.source_height=static_cast<unsigned>(h);
        bool partial=false;image=decode_bmp_for_display(bytes,partial);
        if(partial)info.path="bmp-partial";
    }else if(starts(bytes,{137,80,78,71,13,10,26,10})){
        info.format="PNG";info.path="png-default-image";
        const auto shift=png_header_shift(bytes);
        if(shift)info.path="png-cgbi";
        info.source_width=u32(bytes,16+shift,false);info.source_height=png_display_height(bytes);
        const bool animated=has_apng_control(bytes);
        const bool large=!animated&&U(info.source_width)*info.source_height>16ULL*1024*1024;
        const auto maxPng=limits.jpeg_coded_pixels==ThumbnailLimits{}.jpeg_coded_pixels
            ?std::min<std::uint64_t>(128ull<<20,limits.decode_work_pixels):limits.jpeg_coded_pixels;
        work(info.admitted_work_pixels,geometry(info.source_width,info.source_height,
            large?maxPng:limits.source_pixels,limits),limits);
        bool have_exif=false,transparency=false;unsigned chunks=0;
        for(std::size_t p=8;p<bytes.size();){
            if(++chunks>limits.metadata_entries)budget("Thumbnail PNG chunk budget");
            if(!animated&&bytes.size()-p<12)break;
            const auto n=u32(bytes,p,false);const auto type=at(bytes,p+4,4);
            if(!animated&&n>bytes.size()-p-12)break;
            // An interrupted IDAT can be followed by a zero-filled extent.
            // It is not a list of zero-size metadata chunks. Let the bounded
            // PNG reader determine which scanlines actually survived.
            if(!animated&&(!std::all_of(type.begin(),type.end(),[](unsigned char c){
                return (c>='A'&&c<='Z')||(c>='a'&&c<='z');
            })||starts(type,{'I','E','N','D'})))break;
            const auto payload=at(bytes,p+8,U(n)+4).first(n);
            if(starts(type,{'t','R','N','S'}))transparency=true;
            if(starts(type,{'e','X','I','f'})){
                if(have_exif)invalid("Thumbnail duplicate PNG Exif");
                have_exif=true;
                if(payload.size()>=8&&(starts(payload,{'I','I'})||starts(payload,{'M','M'})))
                    info.orientation=exif_info(payload,limits,false).orientation;
            }
            if(animated&&starts(type,{'I','D','A','T'}))break;
            p+=std::size_t(n)+12;
        }
        if(large){
            info.path="png-streamed";
            image=decode_png_reduced(bytes,edge);
        }else if(!animated){
            if(info.orientation==1&&U(info.source_width)*info.source_height>=65536&&
               bytes.size()>28+shift&&bytes[28+shift]==0&&std::max(info.source_width,info.source_height)>edge){
                try{
                    ThumbnailRows rows(info.source_width,info.source_height,edge,limits,cancellation);
                    // Integrate in source channel order. Only the small
                    // thumbnail needs a red/blue swap after area filtering.
                    bool rgb=false;
                    png_thumbnail_rows(bytes,[&](View line,unsigned channels){
                        rgb=channels!=0;
                        if(channels==3)rows.png_row<3,false>(line);
                        else if(!channels&&!transparency&&(bytes[25+shift]==0||bytes[25+shift]==2))rows.png_row<4,false>(line);
                        else rows.png_row<4,true>(line);
                    });
                    auto result=rows.finish();
                    if(rgb)for(std::size_t i=0;i<result.pixels.size();i+=4)
                        std::swap(result.pixels[i],result.pixels[i+2]);
                    info.decoded_width=info.source_width;info.decoded_height=info.source_height;
                    return {std::move(result),info};
                }catch(const ThumbnailError&){throw;}
                catch(const std::runtime_error&){cancellation.check();} // HDR or display recovery
            }
            auto png=decode_png_for_display(bytes);
            if(png.embedded){
                info.path="png-embedded";
                work(info.admitted_work_pixels,geometry(png.image.width,png.image.height,limits.source_pixels,limits),limits);
            }else if(png.partial)info.path="png-partial";
            image=std::move(png.image);
        }
        else{
            info.path="apng-default-bounded";
            try{
                if(compact_poster()&&bytes.size()>28&&!bytes[28]){
                    AnimationRows packed;
                    bool same=false;
                    image=packed.collect(info.source_width,info.source_height,[&](const PngRow& sink){
                        decode_apng_default(bytes,&sink,&same);
                    },&same);
                    if(packed.matches(image))return reduce_poster(packed);
                }else image=decode_apng_default(bytes);
            }catch(const ThumbnailError&){throw;}
            catch(const std::runtime_error&){
                image=apng_first_rectangle(bytes);
                info.path="apng-first-rectangle";
            }
        }
    }else if(starts(bytes,{'G','I','F','8','7','a'})||starts(bytes,{'G','I','F','8','9','a'})){
        info.format="GIF";info.path="gif-first-frame";
        try{
            const auto end=gif_first_end(bytes,limits,info);
            auto gif=decode_gif_poster_prefix(bytes.first(end),compact_poster());
            gif.width=info.source_width;gif.height=info.source_height;
            auto& first=gif.frames.front();
            if(!first.x&&!first.y&&first.image.width==gif.width&&first.image.height==gif.height){
                if(!first.indices.empty()){
                    ThumbnailRows rows(gif.width,gif.height,edge,limits,cancellation);
                    info.decoded_width=gif.width;info.decoded_height=gif.height;
                    if(rows.try_indexed(first.indices,first.palette))return {rows.finish(),info};
#ifdef CPV_ARM64
                    // Retain NEON integration for other transparent and
                    // dense inputs. Verified complete rows need no clear.
#ifdef __APPLE__
                    if(!gif_detail::append_rows(first.indices,first.image.pixels,gif.width,first.palette))
#endif
                    {
                        first.image.pixels.resize(first.indices.size()*4);
                        gif_detail::expand_rows(first.indices.data(),first.image.pixels.data(),
                                                first.indices.size(),gif.width,first.palette);
                    }
#else
                    std::vector<std::uint8_t> line(4*gif.width);
                    for(unsigned y=0;y<gif.height;){
                        const auto* p=first.indices.data()+std::size_t(y)*gif.width;
                        unsigned n=1;
                        while(n<gif.height-y&&!std::memcmp(p,p+std::size_t(n)*gif.width,gif.width))++n;
                        gif_detail::expand(p,line.data(),gif.width,first.palette);
                        rows.append_equal(line,n);
                        y+=n;
                    }
                    return {rows.finish(),info};
#endif
                }
                image=std::move(first.image);
            }
            else{GifCanvas canvas(gif);image=canvas.show(first);}
        }catch(const std::runtime_error& error){
            const auto* failure=dynamic_cast<const ThumbnailError*>(&error);
            if(failure&&failure->reason()!=ThumbnailFailure::invalid)throw;
            const auto available=limits.decode_work_pixels-info.admitted_work_pixels;
            image=recover_gif_frame(bytes,std::min(limits.source_pixels,available),limits.source_axis,
                                    limits.metadata_entries,limits.indexed_frames);
            info.source_width=image.width;info.source_height=image.height;
            work(info.admitted_work_pixels,U(image.width)*image.height,limits);
            info.path="gif-partial";
        }
    }else if(has_webp_signature(bytes)){
        info.format="WebP";info.path="webp-first-frame";
        const auto container=parse_webp_for_display(bytes,true);
        info.source_width=container.width;info.source_height=container.height;
        work(info.admitted_work_pixels,geometry(container.width,container.height,limits.source_pixels,limits),limits);
        if(container.frames.empty()||container.frames.size()>limits.indexed_frames)budget("Thumbnail WebP frame budget");
        const auto& frame=container.frames.front();
        work(info.admitted_work_pixels,geometry(frame.width,frame.height,limits.source_pixels,limits),limits);
        if(container.exif){
            auto exif=at(bytes,container.exif->offset,container.exif->size);
            if(starts(exif,{'E','x','i','f',0,0}))exif=exif.subspan(6);
            info.orientation=exif_info(exif,limits,false).orientation;
        }
        if(!container.animated){
            bool partial=false;
            image=decode_webp_still_for_display(bytes,frame,partial);
            if(partial)info.path="webp-partial";
        }else{
            AnimationRows packed;
            const bool compact=compact_poster()&&!frame.x&&!frame.y&&
                frame.width==container.width&&frame.height==container.height;
            auto first=decode_webp_frame(bytes,frame,compact?&packed:nullptr);
            if(packed.matches(first))return reduce_poster(packed);
            if(!frame.x&&!frame.y&&first.width==container.width&&first.height==container.height)
                image=std::move(first);
            else{
                WebpCanvas canvas(container.width,container.height);
                image=canvas.show({std::move(first),frame.x,frame.y,frame.duration_ms,
                    frame.dispose_background,frame.no_blend,frame.codec,frame.alpha_hint});
            }
        }
    }else if(auto format=camera_signature(bytes);!format.empty()||has_cr2_signature(bytes)||has_dng_signature(bytes)){
        const bool canon=has_cr2_signature(bytes);
        CameraInfo camera;
        bool preview_only=false;
        RawInfo d;
        try{
            if(!format.empty()){camera=camera_info(bytes);d=camera;}
            else d=canon?cr2_info(bytes):dng_info(bytes);
        }catch(const std::runtime_error&){
            d=embedded_camera_info(bytes);
            preview_only=true;
        }
        info.format=!format.empty()?format:canon?"CR2":"DNG";info.source_width=d.width;info.source_height=d.height;
        if((format=="ORF"||format=="RAF"||format=="FFF"||format=="IIQ"||format=="RW2"||format=="3FR")&&!d.preview.empty())
            geometry(d.width,d.height,limits.decode_work_pixels,limits);
        else geometry(d.width,d.height,limits.jpeg_coded_pixels,limits);
        if(d.entries>limits.metadata_entries)budget("RAW metadata budget");
        cancellation.check();
        if(!camera.rgb_preview.empty()){
            unsigned w=camera.rgb_width,h=camera.rgb_height;
            U a=U(w)*d.crop_height,b=U(h)*d.crop_width;
            if((camera.rgb_orientation>=5)!=(d.orientation>=5)){
                a=U(h)*d.crop_height;b=U(w)*d.crop_width;
            }
            // Some camera previews have a slightly different border around
            // the active sensor. Never enlarge an undersized embedded image.
            const auto minimum=format=="X3F"&&d.preview.empty()&&edge<=256?std::min(edge,180u):edge;
            if(std::max(w,h)>=minimum&&std::min(a,b)*100>=std::max(a,b)*98){
                auto pixels=geometry(w,h,limits.source_pixels,limits);
                work(info.admitted_work_pixels,pixels,limits);
                info.path="camera-rgb-preview";info.orientation=camera.rgb_orientation;
                image={w,h,std::vector<std::uint8_t>(4*pixels)};
                const auto stride=camera.rgb_stride?camera.rgb_stride:3*w;
                if(stride<3*w||U(stride)*h>camera.rgb_preview.size())budget("RAW preview stride");
                auto dst=image.pixels.data();
                for(unsigned y=0;y<h;++y){
                    auto src=camera.rgb_preview.data()+y*stride;
                    for(unsigned x=0;x<w;++x,src+=3,dst+=4){
                        dst[0]=src[2];dst[1]=src[1];dst[2]=src[0];dst[3]=255;
                    }
                }
            }
        }
        // With the complete ZR file in memory, keep the main 3:2 JPEG.
        // Its MakerNote image has a different rounded aspect ratio.
        if(image.pixels.empty()&&camera.model!="NIKON ZR"&&!camera.small_preview.empty()&&
           camera.small_preview.size()<d.preview.size()){
            try{
                auto h=jpeg_header(camera.small_preview,limits,false);
                // The MakerNote copy may include letterboxing. Reject substantially
                // different framing, and never upscale it to meet a shell request.
                const U a=U(h.width)*d.preview_height,b=U(h.height)*d.preview_width;
                // A 221-pixel Sigma preview fits a 256-pixel shell slot.
                // Keep its native dimensions rather than upscaling.
                const unsigned minimum=format=="X3F"?(edge*4+4)/5:edge;
                if(std::max(h.width,h.height)>=minimum&&std::min(a,b)*100>=std::max(a,b)*95){
                    h.orientation=d.preview_orientation;
                    info.path="camera-small-jpeg";
                    image=jpeg_image(camera.small_preview,h,edge,limits,info,false);
                }
            }catch(const std::runtime_error&){/* Fall through to the full embedded JPEG. */}
        }
        if(image.pixels.empty()&&!camera.sigma_preview.empty()&&edge<=640){
            try{
                auto h=jpeg_header(camera.sigma_preview,limits,false);
                if(h.width==640&&h.height==480){
                    h.orientation=d.preview_orientation;
                    auto mid=jpeg_image(camera.sigma_preview,h,edge,limits,info,false);
                    // Sigma pads 3:2 views vertically inside a 4:3 preview.
                    // Check the border before cropping. Native 4:3 shots
                    // and previews with content at the edges stay intact.
                    if(U(d.preview_width)*2==U(d.preview_height)*3){
                        const unsigned margin=(mid.height-mid.width*2/3)/2;
                        auto black=[&](unsigned row){
                            unsigned dark=0;
                            auto src=mid.pixels.data()+4*row*mid.width;
                            for(unsigned x=0;x<mid.width;++x,src+=4)
                                dark+=std::max({src[0],src[1],src[2]})<24;
                            return dark*10>=mid.width*9;
                        };
                        if(margin&&black(margin/2)&&black(mid.height-1-margin/2)){
                            mid.height-=2*margin;
                            const auto bytes=4*mid.width*mid.height;
                            std::memmove(mid.pixels.data(),mid.pixels.data()+4*margin*mid.width,bytes);
                            mid.pixels.resize(bytes);
                        }
                    }
                    info.path="camera-sigma-preview";
                    image=std::move(mid);
                }
            }catch(const std::runtime_error&){/* Optional MakerNote. Try the primary JPEG. */}
        }
        if(image.pixels.empty()&&!d.preview.empty()&&d.preview_orientation>=1&&d.preview_orientation<=8&&
           (format.empty()&&!canon?suitable(d.preview_width,d.preview_height,d.preview_orientation,d.crop_width,d.crop_height,d.orientation,edge):
            std::min(d.preview_width,d.preview_height)>=edge/4&&std::max(d.preview_width,d.preview_height)>=edge)){
            try{
                auto header=jpeg_header(d.preview,limits,false);
                if(header.width==d.preview_width&&header.height==d.preview_height){
                    header.orientation=d.preview_orientation;info.path=!format.empty()?"camera-jpeg-preview":canon?"cr2-jpeg-preview":"dng-jpeg-preview";
                    image=jpeg_image(d.preview,header,edge,limits,info,false);
                }
            }catch(const std::runtime_error&){/* Optional preview. Recheck the full sensor budget below. */}
        }
        if(image.pixels.empty()&&info.format=="DNG"&&U(d.width)*d.height>limits.source_pixels){
            // A full-resolution camera JPEG may exceed the DNG raster cap,
            // but reduced IDCT can still fit. Require compatible framing.
            try{
                auto embedded=embedded_camera_info(bytes);
                auto header=jpeg_header(embedded.preview,limits,false);
                const U a=U(header.width)*d.crop_height,b=U(header.height)*d.crop_width;
                if(std::max(header.width,header.height)>=edge&&std::min(a,b)*100>=std::max(a,b)*97){
                    header.orientation=d.orientation;
                    info.path="dng-jpeg-preview";
                    image=jpeg_image(embedded.preview,header,edge,limits,info,false);
                }
            }catch(const std::runtime_error&){}
        }
        if(preview_only&&image.pixels.empty())unsupported("No suitable camera JPEG");
        // If a large camera JPEG is absent or invalid, use all calibrated
        // Bayer or X-Trans sites without allocating a full-size BGRA plane.
        // Keep small images and dedicated CRX preview tracks on their
        // established paths. Honour custom shell admission budgets.
        if(image.pixels.empty()&&d.bayer&&!camera.super_ccd&&d.channels==1&&
           (format=="RAF"||format=="NEF"||format=="ARW"||format=="RWL"||format=="RW2"||
            (format=="CR3"&&!camera.reduced_width))&&
           limits.source_pixels==ThumbnailLimits{}.source_pixels&&
           U(d.width)*d.height>limits.source_pixels&&U(d.width)*d.height<=48ULL*1024*1024&&
           std::max(d.crop_width,d.crop_height)>=(camera.xtrans?6u:2u)*edge){
            cancellation.check();
            work(info.admitted_work_pixels,d.work_pixels,limits);
            auto sensor=raw::unpack_camera(bytes);
            cancellation.check();
            info.path="camera-cfa-reduced";info.orientation=1;
            image=raw::render_dng_thumbnail(sensor,edge);
            geometry(image.width,image.height,limits.source_pixels,limits);
        }
        if(image.pixels.empty()&&camera.reduced_width&&camera.reduced_height){
            cancellation.check();
            auto pixels=geometry(camera.reduced_width,camera.reduced_height,limits.source_pixels,limits);
            work(info.admitted_work_pixels,camera.format=="CR3"?pixels:d.work_pixels,limits);
            info.path=camera.format=="CR3"?"camera-crx-preview":"camera-bayer-reduced";info.orientation=1;
            image=decode_camera_preview(bytes,edge);
        }
        if(image.pixels.empty() && format.empty() && !canon &&
           (d.compression==9||d.compression==52546||U(d.width)*d.height>limits.source_pixels||(d.bayer&&d.depth==8)) &&
           std::max(d.crop_width,d.crop_height)>=2*edge && (d.reduced_dng||U(d.width)*d.height*d.channels<=(d.bayer&&d.depth==10?40ULL:32ULL)*1024*1024)){
            cancellation.check();
            work(info.admitted_work_pixels,d.work_pixels*d.channels,limits);
            info.path=d.compression==9?"gpr-wavelet":"dng-sensor-reduced";info.orientation=1;
            image=reduced_dng(bytes,edge);
            geometry(image.width,image.height,limits.source_pixels,limits);
        }
        if(image.pixels.empty()){
            cancellation.check();geometry(d.width,d.height,limits.source_pixels,limits);
            work(info.admitted_work_pixels,d.work_pixels*d.channels,limits);
            info.path=!format.empty()?"camera-native":canon?"cr2-native":"dng-native";info.orientation=1;info.jpeg_denominator=1;
            image=!format.empty()?decode_camera(bytes):canon?decode_cr2(bytes):decode_dng(bytes);
        }
    }else if(!science::signature(bytes)&&(starts(bytes,{'I','I',42,0})||starts(bytes,{'I','I',43,0})||
             starts(bytes,{'M','M',0,42})||starts(bytes,{'M','M',0,43}))){
        return tiff_image(bytes,edge,limits,cancellation);
    }else if(bytes.size()>=8&&starts(bytes.subspan(4),{'f','t','y','p'})){
        bytes=first_avif_file(bytes);
        const auto container=parse_bmff(bytes);
        if((container.sequence_brand&&!container.av1_brand&&container.major_brand!=fourcc('m','i','f','1')&&!heif_timed(container))||(!container.av1_brand&&!container.heif_brand))unsupported("Thumbnail BMFF codec/sequence scope");
        info.orientation=1;info.path="bmff-native-primary";
        cancellation.check();
        if(container.av1_brand){
            info.format="AVIF";
            PreviewWorkers slots(host,bytes.size()>=128*1024);
            auto result=decode_avif_thumbnail(bytes,edge,limits,cancellation,slots.count);
            info.source_width=result.source_width;info.source_height=result.source_height;
            info.admitted_work_pixels=result.admitted_work_pixels;
            if(result.embedded)info.path="avif-thumbnail-item";
            if(result.partial)info.path="avif-partial";
            image=std::move(result.image);
        }else if(container.vvc_brand&&!container.hevc_brand&&!container.avc_brand){
            info.format="HEIF";info.path="vvic-primary";
            image=decode_vvic(bytes,std::min(limits.source_pixels,limits.decode_work_pixels),1);
            info.source_width=image.width;info.source_height=image.height;
            work(info.admitted_work_pixels,geometry(image.width,image.height,limits.source_pixels,limits),limits);
        }else if(container.avc_brand){
            const auto budget=std::min(limits.source_pixels,limits.decode_work_pixels);
            const bool sequence=heif_timed(container);
            info.format=sequence?"AVCS":"AVCI";info.path=sequence?"avcs-poster":"avci-primary";
            image=sequence&&!container.meta?heif_poster(bytes,budget,1):decode_avci(bytes,budget,1);
            info.source_width=image.width;info.source_height=image.height;
            work(info.admitted_work_pixels,geometry(image.width,image.height,limits.source_pixels,limits),limits);
        }else if(!container.meta&&heif_timed(container)){
            info.format="HEIF";info.path="heif-track-poster";
            image=heif_poster(bytes,std::min(limits.source_pixels,limits.decode_work_pixels),1);
            info.source_width=image.width;info.source_height=image.height;
            work(info.admitted_work_pixels,geometry(image.width,image.height,limits.source_pixels,limits),limits);
        }else{
            auto typed=parse_heif_for_display(bytes);
            const auto master=typed.graph.items.primary_id;
            const bool predicted=select_heif_prediction_poster(typed,bytes);
            if(predicted)info.path="heif-reference-poster";
            project_heif_sdr(typed,typed.graph.items.primary_id,bytes);
            info.format="HEIF";const auto selected=heif_thumbnail(bytes,typed,edge,limits);
            const bool reduce=large_heif(typed,selected,limits,bytes);
            bmff_budget(typed,selected,limits,info,reduce);
            if(selected!=typed.graph.items.primary_id)info.path="heif-thumbnail-item";
            PreviewWorkers slots(host,info.admitted_work_pixels>=512*1024);
            const auto workers=slots.count;
            if(predicted&&!reduce&&selected==typed.graph.items.primary_id){
                // The selected intra anchor was charged above. Charge every
                // validated predictive picture before reconstructing it.
                for(auto id=master;id!=selected;){
                    bmff_budget(typed,id,limits,info);
                    const auto& refs=typed.graph.references;
                    const auto edge=std::ranges::find_if(refs,[&](const auto& r){
                        return r.from==id&&r.type==fourcc('p','r','e','d');
                    });
                    if(edge==refs.end()||edge->to.size()!=1)invalid("HEIF prediction source");
                    id=edge->to.front();
                }
                try{
                    image=decode_heif_prediction(bytes,typed,master,workers);
                    info.path="heif-predicted";
                }catch(const std::runtime_error&){
                    cancellation.check();
                    image=decode_heif_image(bytes,typed,selected,workers);
                }
            }else if(reduce){
                info.path="heif-box-4";
                image=reduced_heif(bytes,typed,selected,workers,edge,limits,cancellation,info);
            }else try{
                const OpaqueBands sink=std::ref(consume);
                const bool stream=!decode_policy.scalar&&selected==typed.graph.items.primary_id;
                image=decode_heif_image(bytes,typed,selected,workers,stream?&sink:nullptr);
            }
            catch(const HeifUnsupported&){
                // An unusable optional preview must not hide a supported master.
                const auto primary=typed.graph.items.primary_id;
                if(selected==primary)throw;
                bmff_budget(typed,primary,limits,info);
                info.path="bmff-native-primary";
                image=decode_heif_image(bytes,typed,primary,workers);
            }
        }
    }else if(scene_signature(bytes) && std::memcmp(bytes.data(),"FLIF",4)!=0){
        cancellation.check();
        auto scene=pro::match(bytes,"CSFCHUNK")?layers::clip_poster(bytes):
            (pro::match(bytes,"PK\3\4")||pro::match(bytes,"PXMDMETA"))?
                layers::archive(bytes,edge):docs::thumbnail_scene(bytes);
        info.format=scene.info.format;info.path="native-raster";
        info.source_width=scene.info.width;info.source_height=scene.info.height;
        // Page dimensions and sparse tile directories describe the original
        // canvas. MDP inflates one tile at a time into the reduced grid, so
        // its original uses the coded limit even without a separate preview.
        const bool page=info.format=="PDF" || info.format=="AI" || info.format=="XPS" || info.format=="OXPS";
        work(info.admitted_work_pixels,geometry(info.source_width,info.source_height,
            (page||info.format=="MDP"||info.format=="XCF"||info.format=="KRA"||info.format=="ORA"||info.format=="DjVu"||info.format=="JBIG2"||science::signature(bytes))?limits.jpeg_coded_pixels:limits.source_pixels,limits),limits);
        cancellation.check();image=scene.poster(edge);
    }else if(jxr_signature(bytes)){
        bool damaged=false;
        auto d=read_jxr(bytes,nullptr,&damaged);
        info.format=d.format;info.path=damaged?"jxr-partial":"native-raster";
        info.source_width=d.width;info.source_height=d.height;
        work(info.admitted_work_pixels,geometry(d.width,d.height,limits.source_pixels,limits),limits);
        cancellation.check();read_jxr(bytes,&image,&damaged,edge);
    }else if(auto d=extra_info(bytes);!d.format.empty()){
        info.format=d.format;info.path="native-raster";
        info.source_width=d.width;info.source_height=d.height;
        work(info.admitted_work_pixels,geometry(d.width,d.height,limits.source_pixels,limits),limits);
        cancellation.check();image=decode_extra(bytes,edge);
    }else if(professional_signature(bytes)){
        auto d=professional_info(bytes);
        info.format=d.format;info.source_width=d.width;info.source_height=d.height;
        if(!d.preview.empty()){
            try{
                auto header=jpeg_header(d.preview,limits,false);
                if(suitable(header.width,header.height,1,d.width,d.height,1,std::min(edge,128u))){
                    info.path="photoshop-resource";
                    image=jpeg_image(d.preview,header,edge,limits,info,false);
                }
            }catch(const std::runtime_error&){/* Use the saved composite if available. */}
        }
        if(image.pixels.empty()){
            info.path="professional-reduced";
            info.jpeg_denominator=1;
            work(info.admitted_work_pixels,geometry(d.width,d.height,limits.jpeg_coded_pixels,limits),limits);
            cancellation.check();
            image=decode_professional(bytes,edge);
        }
    }else unsupported("Thumbnail image signature");
    cancellation.check();
    if(bandRows)return {bandRows->finish(),info};
    info.decoded_width=image.width;info.decoded_height=image.height;
    // Only these paths return the whole original display surface for
    // every edge. A preview, scaled decode or recovered frame may differ
    // between requests. Keep straight colour even at native size.
    if(reusableSource&&info.orientation==1&&image.width==info.source_width&&
       image.height==info.source_height&&image.pixels.capacity()<=(4u<<20)&&
       (info.path=="webp-first-frame"||info.path=="apng-default-bounded"||
        info.path=="png-default-image"||info.path=="gif-first-frame")){
        auto bitmap=make_thumbnail(image,edge,1,limits,cancellation);
        if(bytes.size()+image.pixels.capacity()+bitmap.pixels.capacity()<=(16u<<20))
            *reusableSource=std::move(image);
        return {std::move(bitmap),info};
    }
    return {finish_thumbnail(std::move(image),edge,info.orientation,limits,cancellation),info};
}
// Seekable camera streams need only the index and the selected picture.
// Never interpret a partial sensor strip as a complete camera file.
static std::optional<DecodedThumbnail> camera_stream(TiffInput source,View signature,unsigned edge,
        const ThumbnailLimits& limits,ThumbnailCancellation cancel){
    const bool large=source.length>256ULL*1024*1024;
    if(large&&(source.length>sony_arq_limit||!starts(signature,{'I','I',42,0,8,0,0,0})))return {};
    bool tiff=starts(signature,{'I','I',42,0})||starts(signature,{'M','M',0,42});
    bool phase=starts(signature.subspan(8),{'I','I','I','I','C','w','a','R'});
    auto kind=camera_signature(signature);
    if(!tiff&&kind!="RAF"&&kind!="ORF"&&kind!="CR3"&&!starts(signature,{'I','I',85,0}))return {};
    std::vector<std::uint8_t> header(4096);
    source.read(source.context,0,header);
    // Retain the same DNG master, crop and JPEG choice as an in-memory
    // request, including ProRAW files whose root directory is at the end.
    if(tiff&&source.length<=limits.input_bytes&&source.length>=1024*1024){
        const auto root=u32(header,4,header[0]=='I');
        if(has_dng_signature(header)||(root<source.length&&source.length-root<=65536)){
            try{
                header.resize(65536);
                source.read(source.context,4096,std::span(header).subspan(4096));
                auto [d,offset,size]=dng_preview_index(source,header);
                if(!size&&d.compression==9&&d.entries<=limits.metadata_entries&&
                   std::max(d.crop_width,d.crop_height)>=2*edge){
                    geometry(d.width,d.height,limits.jpeg_coded_pixels,limits);
                    ThumbnailDecodeInfo info;
                    work(info.admitted_work_pixels,d.work_pixels,limits);
                    cancel.check();
                    auto image=gpr_stream_thumbnail(source,header,edge);
                    geometry(image.width,image.height,limits.source_pixels,limits);
                    info.format="DNG";info.path="gpr-wavelet";info.orientation=1;
                    info.source_width=d.width;info.source_height=d.height;
                    info.decoded_width=image.width;info.decoded_height=image.height;
                    cancel.check();
                    return DecodedThumbnail{finish_thumbnail(std::move(image),edge,1,limits,cancel),info};
                }
                // L2D-20c stores a 4:3 JPEG of the optical area, including
                // a small border. Match the large-DNG preview used when
                // decoding from memory, without fetching the sensor tiles.
                const bool bordered=d.width==5280&&d.height==3956&&d.crop_width==5272&&
                    d.crop_height==3948&&d.compression==7&&d.bayer&&d.preview_width==960&&
                    d.preview_height==720&&d.preview_orientation==d.orientation&&edge<=960&&
                    U(d.width)*d.height>limits.source_pixels;
                if(size&&size<=16u*1024*1024&&d.entries<=limits.metadata_entries&&
                   (bordered||suitable(d.preview_width,d.preview_height,d.preview_orientation,
                            d.crop_width,d.crop_height,d.orientation,edge))){
                    geometry(d.width,d.height,limits.jpeg_coded_pixels,limits);
                    cancel.check();
                    std::vector<std::uint8_t> data(size);
                    source.read(source.context,offset,data);
                    auto h=jpeg_header(data,limits,false);
                    if(h.width==d.preview_width&&h.height==d.preview_height){
                        h.orientation=d.preview_orientation;
                        ThumbnailDecodeInfo info;
                        info.format="DNG";info.path="dng-jpeg-preview";
                        info.source_width=d.width;info.source_height=d.height;
                        auto image=jpeg_image(data,h,edge,limits,info,false);
                        info.decoded_width=image.width;info.decoded_height=image.height;
                        cancel.check();
                        return DecodedThumbnail{finish_thumbnail(std::move(image),edge,info.orientation,limits,cancel),info};
                    }
                }
            }catch(const std::runtime_error&){cancel.check();}
            header.resize(4096);
        }
    }
    if(starts(header,{'M','M',0,42})&&u32(header,4,false)>=2*1024*1024&&
       limits.decode_work_pixels==ThumbnailLimits{}.decode_work_pixels){
        CameraInfo camera;
        Image im;
        try{im=sinar_thumbnail(source,u32(header,4,false),edge,camera);}
        catch(const std::runtime_error&){cancel.check();return {};}
        ThumbnailDecodeInfo info;
        info.format=camera.format;
        info.source_width=camera.width;info.source_height=camera.height;
        info.path=camera.rgb_width==im.width&&camera.rgb_height==im.height?"camera-rgb-preview":"camera-bayer-reduced";
        info.orientation=camera.rgb_orientation;
        info.decoded_width=im.width;info.decoded_height=im.height;
        work(info.admitted_work_pixels,camera.work_pixels,limits);
        cancel.check();
        return DecodedThumbnail{finish_thumbnail(std::move(im),edge,info.orientation,limits,cancel),info};
    }
    // Large Leaf backs store packet data after the initial TIFF directory.
    if(source.length>limits.input_bytes&&starts(header,{'M','M',0,42})&&u32(header,4,false)==8){
        auto n=u16(header,8,false);
        if(n<340)for(unsigned j=0;j<n;++j)
            if(u16(header,10+12*j,false)==34310){
                header.resize(65536);
                source.read(source.context,4096,std::span(header).subspan(4096));
                break;
            }
    }
    // A linear DNG can store a small display JPEG before a much larger
    // sensor strip. Seek straight to it even below the shell input limit.
    bool seekDng=false,stripRows=false;
    if(tiff&&has_dng_signature(header)){
        const bool little=header[0]=='I';
        const auto root=u32(header,4,little);
        seekDng=source.length>limits.input_bytes;
        // has_dng_signature already checked this complete IFD span.
        for(unsigned i=0,n=u16(header,root,little);i<n;++i){
            unsigned pos=root+2+12*i;
            if(u16(header,pos,little)==273&&u32(header,pos+4,little)>1024)stripRows=true;
            if(u16(header,pos,little)==259&&u16(header,pos+2,little)==3&&
               u32(header,pos+4,little)==1&&u16(header,pos+8,little)==52546)seekDng=true;
        }
    }
    if(tiff&&!large&&source.length>limits.input_bytes&&
       limits.decode_work_pixels==ThumbnailLimits{}.decode_work_pixels){
        const unsigned p=u32(header,4,header[0]=='I');
        if(stripRows||(p<source.length&&source.length-p<=256*1024)){
            try{
                DngInfo d;
                if(stripRows){
                    header.resize(256*1024);
                    source.read(source.context,4096,std::span(header).subspan(4096));
                }
                auto im=strip_dng_thumbnail(source,header,edge,d);
                ThumbnailDecodeInfo info;
                geometry(d.width,d.height,limits.jpeg_coded_pixels,limits);
                if(d.work_pixels>limits.source_pixels)budget("DNG strip sample budget");
                work(info.admitted_work_pixels,d.work_pixels,limits);
                info.format="DNG";info.path="dng-strip-reduced";
                info.source_width=d.width;info.source_height=d.height;
                info.decoded_width=im.width;info.decoded_height=im.height;
                cancel.check();
                return DecodedThumbnail{finish_thumbnail(std::move(im),edge,1,limits,cancel),info};
            }catch(const std::runtime_error&){cancel.check();}
        }
    }
    if(tiff&&!phase&&!has_cr2_signature(header)&&camera_signature(header).empty()&&!seekDng){
        // Later TIFF directories in Hasselblad FFF need a larger prefix.
        if(!starts(header,{'M','M'})||u32(header,4,false)>=2*1024*1024||u32(header,4,false)<4096)return {};
    }
    if(phase)return {};
    auto target=std::min<U>(source.length,starts(header,{'M','M'})&&u32(header,4,false)>=4096?
        std::min<U>(2*1024*1024,u32(header,4,false)+65536ull):256*1024ull);
    auto cachedBytes=header.size();
    header.resize(static_cast<std::size_t>(target));
    source.read(source.context,cachedBytes,std::span(header).subspan(cachedBytes));
    if(large&&camera_signature(header)!="ARQ")return {};
    auto r=camera_preview_range(header,source.length,edge);
    // In some NEFs the sub-IFDs follow a large MakerNote thumbnail.
    // Grow once, then rebuild all borrowed spans before using either JPEG.
    if(!r.size&&r.format=="NEF"&&!r.small_preview.empty()&&
       r.pending_directory&&r.pending_directory<=(512u<<10)-6){
        const auto at=header.size();
        header.resize(static_cast<std::size_t>(std::min<U>(source.length,512u<<10)));
        source.read(source.context,at,std::span(header).subspan(at));
        r=camera_preview_range(header,source.length,edge);
    }
    if(!r.size)return {};
    ThumbnailDecodeInfo info;
    info.format=r.format;
    info.orientation=r.orientation;
    Image im;
    auto load=[&](unsigned size){
        std::vector<std::uint8_t> data(size);
        unsigned cached=r.offset<header.size()?std::min(unsigned(header.size()-r.offset),size):0;
        if(cached)std::copy_n(header.data()+r.offset,cached,data.data());
        if(cached<size)source.read(source.context,U(r.offset)+cached,std::span(data).subspan(cached));
        return data;
    };
    if(r.rgb_width){
        if(std::max(r.rgb_width,r.rgb_height)<edge)return {};
        auto n=geometry(r.rgb_width,r.rgb_height,limits.source_pixels,limits);
        work(info.admitted_work_pixels,n,limits);
        auto data=load(r.size);
        info.path="camera-rgb-preview";
        im={r.rgb_width,r.rgb_height,std::vector<std::uint8_t>(4*n)};
        for(std::size_t i=0;i<n;++i){
            auto dst=im.pixels.data()+i*4;
            dst[0]=data[i*3+2];dst[1]=data[i*3+1];dst[2]=data[i*3];dst[3]=255;
        }
        info.source_width=r.rgb_width;info.source_height=r.rgb_height;
    }else{
        if(!r.small_preview.empty()&&r.small_preview.size()<r.size){
            try{
                auto h=jpeg_header(r.small_preview,limits,false);
                auto prefix=load(std::min(r.size,65536u));
                // The ordinary shell path checks the aspect against the main JPEG.
                auto main=jpeg_header(prefix,limits,false,true);
                U a=U(h.width)*main.height,b=U(h.height)*main.width;
                if(std::max(h.width,h.height)>=edge&&std::min(a,b)*100>=std::max(a,b)*95){
                    h.orientation=r.orientation;
                    info.path="camera-small-jpeg";
                    im=jpeg_image(r.small_preview,h,edge,limits,info,false);
                    info.source_width=main.width;info.source_height=main.height;
                }
            }catch(const std::runtime_error&){cancel.check();}
        }
        if(im.pixels.empty()){
            auto data=load(r.size);
            auto h=jpeg_header(data,limits,false);
            if(r.format!="MOS"&&(std::max(h.width,h.height)<edge||std::min(h.width,h.height)<edge/4))return {};
            h.orientation=r.orientation;
            info.path=r.format=="CR2"?"cr2-jpeg-preview":r.format=="DNG"?"dng-jpeg-preview":"camera-jpeg-preview";
            im=jpeg_image(data,h,edge,limits,info,false);
            info.source_width=h.width;info.source_height=h.height;
        }
    }
    cancel.check();
    info.decoded_width=im.width;info.decoded_height=im.height;
    return DecodedThumbnail{finish_thumbnail(std::move(im),edge,info.orientation,limits,cancel),info};
}
// Seek only for a complete front-loaded HEIF index followed by a final
// mdat. Unselected extents remain file-relative and cannot be decoded
// from this buffer. Any fallback starts over with a complete snapshot.
static std::optional<DecodedThumbnail> linked_preview(ThumbnailInputStream& stream,
        unsigned edge,const ThumbnailLimits& limits,ThumbnailCancellation cancel){
    U length=0;
    if(!edge||edge>1024||limits.input_bytes!=64ULL*1024*1024||!stream.length(length)||
       length<512*1024||length>limits.input_bytes||!stream.seek(0))return {};
    std::vector<std::uint8_t> data;
    auto append=[&](std::size_t count){
        auto pos=data.size();data.resize(pos+count);
        while(pos<data.size()){
            cancel.check();
            auto block=std::span(data).subspan(pos,std::min<std::size_t>(65536,data.size()-pos));
            auto got=stream.read(block);
            if(!got.bytes||got.bytes>block.size()||(got.end&&pos+got.bytes!=data.size()))
                invalid("Thumbnail HEIF preview read");
            pos+=got.bytes;
        }
    };
    append(12);
    if(u32(data,4,false)!=fourcc('f','t','y','p'))return {};
    append(16384-data.size());
    std::size_t end=0;
    while(end+8<=data.size()&&u32(data,end+4,false)!=fourcc('m','d','a','t')){
        const auto size=u32(data,end,false);
        if(size<8||size>256u*1024-end)return {};
        // Portrait HEICs can carry many auxiliary images and a larger
        // front index. Fetch only the declared box and the next header.
        end+=size;
        if(end+16>data.size())append(end+16-data.size());
    }
    if(end+8>data.size())return {};
    const auto size=u32(data,end,false);
    // A final top-level mdat with size zero extends to EOF. The parser
    // checks the item extents against the actual seekable stream length.
    const unsigned header=size==1?16:8;
    if(end+header>data.size()||(size&&(size==1?integer(data,end+8,8,false):size)!=length-end))return {};
    data.resize(end);
    const auto file=parse_bmff(data);
    if(!file.heif_brand||file.av1_brand||file.sequence_brand)return {};
    auto h=parse_heif_for_display(data,std::size_t(length));
    auto fetch=[&](HeifItem& item){
        if(item.method)return true;
        if(item.extents.size()>16||item.total_size>512*1024-data.size())return false;
        for(auto& e:item.extents){
            if(e.offset<end+header||!stream.seek(e.offset))return false;
            e.offset=data.size();append(e.size);
        }
        return true;
    };
    // Grid descriptors are small and may be needed for SDR gain-map validation.
    unsigned grids=0;
    for(auto& item:h.graph.items.items)if(item.type==fourcc('g','r','i','d')){
        if(++grids>8||item.total_size>12||!fetch(item))return {};
    }
    const auto primary=h.graph.items.primary_id;
    project_heif_sdr(h,primary,data);
    const auto id=heif_thumbnail(data,h,edge,limits);
    if(id==primary||select_heif_alpha(h,id,data))return {};
    ThumbnailDecodeInfo info;info.path="heif-thumbnail-item";info.format="HEIF";info.orientation=1;
    bmff_budget(h,id,limits,info);
    for(auto& item:h.graph.items.items)if(item.id==id){
        if(item.type!=fourcc('h','v','c','1')||!fetch(item))return {};
        auto image=decode_heif_direct(data,h,id,1);
        info.decoded_width=image.width;info.decoded_height=image.height;
        return DecodedThumbnail{finish_thumbnail(std::move(image),edge,1,limits,cancel),info};
    }
    return {};
}
DecodedThumbnail decode_thumbnail_stream(ThumbnailInputStream& stream,std::uint32_t edge,
    const ThumbnailLimits& limits,ThumbnailCancellation cancel,ThumbnailAdmission* host){
    cancel.check();
    // Seek directly to overviews and selected blocks. Keep the snapshot
    // fallback for RAW containers sharing the TIFF signature.
    U length=0;
    std::array<std::uint8_t,16> b{};
    View signature;
    if(edge&&limits.input_bytes==ThumbnailLimits{}.input_bytes&&limits.output_edge&&limits.output_edge<=1024&&
       limits.jpeg_coded_pixels==ThumbnailLimits{}.jpeg_coded_pixels&&limits.source_axis==65536&&
       limits.metadata_entries==4096&&limits.source_pixels==ThumbnailLimits{}.source_pixels&&
       stream.length(length)&&length>=512*1024&&stream.seek(0)){
        struct Source {
            ThumbnailInputStream& stream;
            ThumbnailCancellation cancel;
            U remaining;
            static void read(void* pointer,U offset,std::span<std::uint8_t> bytes){
                auto& self=*static_cast<Source*>(pointer);
                self.cancel.check();
                if(bytes.size()>self.remaining)budget("Thumbnail TIFF byte budget");
                self.remaining-=bytes.size();
                if(!self.stream.seek(offset))invalid("Thumbnail TIFF seek");
                while(!bytes.empty()){
                    self.cancel.check();
                    const auto result=self.stream.read(bytes);
                    if(!result.bytes||result.bytes>bytes.size())invalid("Thumbnail TIFF short read");
                    bytes=bytes.subspan(result.bytes);
                    if(result.end&&!bytes.empty())invalid("Thumbnail TIFF early EOF");
                }
            }
        } src{stream,cancel,limits.input_bytes};
        try{
            Source::read(&src,0,b);
            signature=b;
            // The default APNG image ends at the first non-IDAT header.
            // A complete valid poster needs no later fdAT payload. Keep
            // seeking bounded and leave any recovery to the full snapshot.
            if(length<=limits.input_bytes&&starts(b,{137,80,78,71,13,10,26,10})){
                std::vector<std::uint8_t> prefix(1024);
                Source::read(&src,0,prefix);
                if(has_apng_control(prefix)){
                    const U cap=std::min<U>(length,8u<<20);
                    auto fetch=[&](U end){
                        if(end>cap)return false;
                        const auto pos=prefix.size();
                        if(end>pos){
                            prefix.resize(static_cast<std::size_t>(std::min<U>(cap,std::max<U>(end,pos*2))));
                            Source::read(&src,pos,std::span(prefix).subspan(pos));
                        }
                        return true;
                    };
                    bool idat=false;
                    U pos=8;
                    for(unsigned n=0;n<limits.metadata_entries&&fetch(pos+8);++n){
                        const auto kind=u32(prefix,pos+4,false);
                        if(kind==fourcc('I','D','A','T'))idat=true;
                        else if(idat){
                            auto result=decode_thumbnail(View(prefix).first(pos+8),edge,limits,cancel,host);
                            if(result.info.path=="apng-default-bounded")return result;
                            break;
                        }
                        pos+=12ull+u32(prefix,pos,false);
                    }
                }
            }
            if(length>6404096&&starts(b,{255,216,255,225})&&
               starts(signature.subspan(6),{'E','x','i','f',0,0,'M','M'})){
                std::array<std::uint8_t,512> prefix{};
                Source::read(&src,0,prefix);
                const auto n=broadcom_preview_size(prefix,length);
                if(n>=prefix.size()&&n<=src.remaining){
                    std::array<std::uint8_t,274> block{};
                    Source::read(&src,n,block);
                    if(broadcom_preview_size(prefix,length,block)==n){
                        std::vector<std::uint8_t> jpeg(n);
                        std::copy(prefix.begin(),prefix.end(),jpeg.begin());
                        Source::read(&src,prefix.size(),std::span(jpeg).subspan(prefix.size()));
                        auto result=decode_thumbnail(jpeg,edge,limits,cancel,host);
                        result.info.format="RAW";result.info.path="camera-jpeg-preview";
                        return result;
                    }
                }
            }
            // A small declared BMP inside an oversized stream is not an
            // eligible raster. Reject after the signature, before any seek.
            const bool streamedBmp=starts(b,{'B','M'})&&
                (length<=limits.input_bytes||!u32(b,2,true)||u32(b,2,true)>limits.input_bytes);
            if(limits.large_flat_stream&&limits.decode_work_pixels==ThumbnailLimits{}.decode_work_pixels&&
               limits.resize_taps==ThumbnailLimits{}.resize_taps&&length>16ull*1024*1024&&
               (streamedBmp||starts(b,{'P','5'})||starts(b,{'P','6'}))){
                TiffInput input{length,&src,Source::read};
                if(auto f=flat_probe(input);f&&(f->large()||length>limits.input_bytes)){
                    src.remaining=f->stride*f->height;
                    auto image=flat_region(input,*f,f->overview(std::min(edge,limits.output_edge)));
                    cancel.check();
                    ThumbnailDecodeInfo info;
                    info.format=f->rgb?"PNM":"BMP";info.path="streamed-raster";
                    info.source_width=f->width;info.source_height=f->height;
                    info.decoded_width=image.width;info.decoded_height=image.height;
                    info.admitted_work_pixels=U(f->width)*f->height;
                    return {{image.width,image.height,std::move(image.pixels),false},info};
                }
            }
            if(starts(b,{'B','M'})&&length<=limits.input_bytes&&limits.frames&&limits.frames<=4096&&
               limits.indexed_frames&&limits.indexed_frames<=4096&&limits.decode_work_pixels&&
               limits.decode_work_pixels<=256ull*1024*1024){
                // Only plain BI_RGB. Read forward in bounded strips, skip the
                // unused header gap and trailer. A partial final pad is legal.
                std::array<std::uint8_t,54> header{};
                std::copy(b.begin(),b.end(),header.begin());
                Source::read(&src,16,std::span(header).subspan(16));
                const auto dib=u32(header,14,true),offset=u32(header,10,true);
                const auto w=u32(header,18,true),sh=u32(header,22,true);
                const bool top=sh>>31;
                const auto h=top?0u-sh:sh;
                const unsigned bits=u16(header,28,true);
                const U stride=(U(w)*bits+31)/32*4;
                if(dib>=40&&14ull+dib<=offset&&offset<=length&&u16(header,26,true)==1&&
                   (bits==24||bits==32)&&!u32(header,30,true)&&w&&h&&w<=limits.source_axis&&h<=limits.source_axis&&
                   stride*(h-1)+U(w)*(bits/8)<=length-offset){
                    ThumbnailDecodeInfo info;
                    info.format="BMP";info.path="bmp-native";
                    info.decoded_width=info.source_width=w;info.decoded_height=info.source_height=h;
                    work(info.admitted_work_pixels,geometry(w,h,limits.source_pixels,limits),limits);
                    ThumbnailRows rows(w,h,edge,limits,cancel,!top);
                    const unsigned cap=cancel.requested||decode_policy.serial?256u<<10:2u<<20;
                    const unsigned batch=std::min(h,std::max(1u,unsigned(cap/stride)));
                    std::vector<std::uint8_t> block(batch*stride);
                    for(unsigned first=0;first<h;){
                        auto n=std::min(batch,h-first);
                        auto pos=offset+stride*first;
                        Source::read(&src,pos,std::span(block).first(std::min(n*stride,length-pos)));
                        if(bits==24)rows.batch<3,false>(block,stride,n);
                        else rows.batch<4,false>(block,stride,n);
                        first+=n;
                    }
                    return {rows.finish(),info};
                }
            }
            if(starts(b,{255,255,255,255,255,255,255,255})||starts(b,{'P','C','D','_','O','P','A'})||starts(b,{'D','D','S',' '})||starts(b,{0xab,'K','T','X',' '})||
               starts(b,{'s','B'})||starts(b,{'P','V','R',3})||starts(b,{'V','T','F',0})||starts(b,{'B','L','P'})){
                Image image;
                auto d=texture_thumbnail({length,&src,Source::read},std::min(edge,limits.output_edge),image);
                ThumbnailDecodeInfo info;
                info.format=d.format;info.path="texture-level";
                info.source_width=d.width;info.source_height=d.height;
                info.decoded_width=image.width;info.decoded_height=image.height;
                work(info.admitted_work_pixels,geometry(d.width,d.height,limits.jpeg_coded_pixels,limits),limits);
                work(info.admitted_work_pixels,geometry(image.width,image.height,limits.source_pixels,limits),limits);
                cancel.check();
                return {finish_thumbnail(std::move(image),edge,1,limits,cancel),info};
            }
            // Identify scientific containers without adding a second read for
            // ordinary images. A seekable volume needs only its selected plane.
            bool ndBoxes=false;
            if(science::nd_legacy_head(b)){
                std::array<std::uint8_t,40> footer{};
                Source::read(&src,length-40,footer);
                ndBoxes=science::nd_footer(footer,true);
            }
            if(ndBoxes||science::signature(b)||starts(b,{0xda,0xce,0xbe,0x0a})||starts(b,{92,1,0,0})||starts(b,{0,0,1,92})||
               starts(b,{28,2,0,0})||starts(b,{0,0,2,28})||
               std::all_of(b.begin(),b.end(),[](auto v){return !v;})||
               ((b[0]||b[1])&&(b[4]||b[5])&&(b[8]||b[9])&&!b[2]&&!b[3]&&!b[6]&&!b[7]&&!b[10]&&!b[11])||
               ((b[2]||b[3])&&(b[6]||b[7])&&(b[10]||b[11])&&!b[0]&&!b[1]&&!b[4]&&!b[5]&&!b[8]&&!b[9])){
                TiffInput input{length,&src,Source::read};
                std::array<std::uint8_t,540> header{};
                Source::read(&src,0,header);
                if(ndBoxes||science::signature(header)){
                    bool flat16=false;
                    auto volume=science::parse(input,&flat16);
                    if(flat16&&limits.large_flat_stream&&limits.decode_work_pixels==ThumbnailLimits{}.decode_work_pixels)
                        src.remaining=128ull<<20; // One validated raw plane, no compressed payloads.
                    ThumbnailDecodeInfo info;
                    info.format=volume.info.format;info.path=volume.preview?"scientific-thumbnail":"scientific-plane";
                    info.source_width=volume.info.width;info.source_height=volume.info.height;
                    work(info.admitted_work_pixels,geometry(volume.info.width,volume.info.height,limits.jpeg_coded_pixels,limits),limits);
                    auto im=volume.poster(std::min(edge,limits.output_edge));
                    info.decoded_width=im.width;info.decoded_height=im.height;
                    work(info.admitted_work_pixels,geometry(im.width,im.height,limits.source_pixels,limits),limits);
                    cancel.check();
                    return {finish_thumbnail(std::move(im),edge,1,limits,cancel),info};
                }
            }
            bool rar=starts(b,{'R','a','r','!',26,7});
            // SAI2 places a small JSSF thumbnail before the layer tiles.
            // Read only the header, directory and thumbnail when contiguous.
            const bool sai=std::equal(b.begin(),b.end(),"SAI-CANVAS-TYPE0");
            const bool mdi=starts(b,{'m','d','i','p','a','c','k',0});
            const bool pdn=starts(b,{'P','D','N','3'});
            if(pdn||mdi||sai||rar||starts(b,{'P','X','M','D','M','E','T','A'})||starts(b,{'P','K',3,4})){
                auto requested=std::min(edge,limits.output_edge);
                if(starts(b,{'P','K',3,4})){
                    layers::Archive zip{TiffInput{length,&src,Source::read}};
                    layers::CameraPackage package(zip);
                    if(!package.member.empty()&&package.entry.size>=4096){
                        // Offsets in a stored member are relative to the camera
                        // file. Never let the preview reader cross its end.
                        struct Member {
                            Source* input;
                            U start,size;
                            View prefix,tail;
                            static void read(void* ctx,U at,std::span<std::uint8_t> out){
                                auto& m=*static_cast<Member*>(ctx);
                                if(at>m.size||out.size()>m.size-at)invalid("Thumbnail EIP extent");
                                if(m.input)Source::read(m.input,m.start+at,out);
                                else{
                                    if(at>=m.size-m.tail.size()){
                                        std::copy_n(m.tail.data()+(at-(m.size-m.tail.size())),out.size(),out.data());
                                    }else{
                                        if(at>m.prefix.size()||out.size()>m.prefix.size()-at)
                                            invalid("Thumbnail outside EIP preview window");
                                        std::copy_n(m.prefix.data()+at,out.size(),out.data());
                                    }
                                }
                            }
                        } m{&src,package.offset,package.entry.size,{},{}};
                        std::vector<std::uint8_t> prefix,tail;
                        if(package.entry.method){
                            const unsigned bound=package.extension=="IIQ"?65536u:4u<<20;
                            auto input=zip.read(package.offset,std::min(bound,package.entry.packed));
                            prefix=deflate::inflate_camera_member(input,std::min(bound,package.entry.size),true);
                            m.input=nullptr;
                            m.prefix=prefix;
                        }
                        std::array<std::uint8_t,4096> header{};
                        Member::read(&m,0,header);
                        TiffInput inner{m.size,&m,Member::read};
                        if(package.extension=="IIQ"&&starts(header,{'I','I',42,0})&&
                           starts(View(header).subspan(8),{'I','I','I','I','C','w','a','R'})){
                            if(package.entry.method&&u32(header,4,true)>=prefix.size()){
                                auto n=std::min(2u<<20,package.entry.packed);
                                auto input=zip.read(package.offset+package.entry.packed-n,n);
                                tail=layers::CameraPackage::preview_tail(input,std::min(4u<<20,package.entry.size));
                                m.tail=tail;
                            }
                            auto result=tiff_image(inner,requested,limits,cancel);
                            result.info.format="EIP";
                            return result;
                        }
                        if(package.matches(header)){
                            if(auto result=camera_stream(inner,header,requested,limits,cancel)){
                                result->info.format="EIP";
                                return std::move(*result);
                            }
                        }
                    }
                }
                auto cover=[&]() -> std::optional<layers::Quick>{
                    TiffInput input{length,&src,Source::read};
                    if(pdn){
                        const unsigned lengthXml=b[4]+256u*b[5]+65536u*b[6];
                        if(lengthXml>(4u<<20)||length<7+lengthXml)return {};
                        std::vector<std::uint8_t> prefix(7+lengthXml);
                        Source::read(&src,0,prefix);
                        auto result=layers::pdn_thumbnail(prefix);
                        if(std::max(result.image.width,result.image.height)<std::min(128u,requested))return {};
                        return result;
                    }
                    if(mdi){
                        std::vector<std::uint8_t> prefix(20);
                        Source::read(&src,0,prefix);
                        auto xml=u32(prefix,12,true);
                        if(xml>(8u<<20)||length<20+xml+132)return {};
                        prefix.resize(20+xml+132);
                        Source::read(&src,20,std::span(prefix).subspan(20));
                        auto n=u32(prefix,20+xml+4,true);
                        if(n<132||n>(4u<<20)||length<20+xml+n)return {};
                        auto pos=prefix.size();
                        prefix.resize(20+xml+n);
                        Source::read(&src,pos,std::span(prefix).subspan(pos));
                        auto result=layers::mdi_thumbnail(prefix);
                        if(std::max(result.image.width,result.image.height)<requested)return {};
                        return result;
                    }
                    if(sai){
                        std::vector<std::uint8_t> prefix(64);
                        Source::read(&src,0,prefix);
                        auto n=u32(prefix,32,true);
                        if(n<2||n>4096)return {};
                        prefix.resize(64+16*n);
                        Source::read(&src,64,std::span(prefix).subspan(64));
                        if(u32(prefix,64,true)!=0x6d756874)return {};
                        auto end=u32(prefix,88,true);
                        if(end<=prefix.size()||end>length||end>(16u<<20))return {};
                        auto pos=prefix.size();
                        prefix.resize(end);
                        Source::read(&src,pos,std::span(prefix).subspan(pos));
                        auto scene=layers::parse(prefix);
                        return layers::Quick{scene.poster(requested),scene.info.format,scene.info.width,scene.info.height};
                    }
                    if(!rar)return layers::archive_thumbnail(input,requested);
                    auto book=docs::rar(input);
                    return layers::Quick{book.poster(requested),book.info.format,book.info.width,book.info.height};
                };
                if(auto result=cover()){
                    ThumbnailDecodeInfo info;
                    info.format=result->format;info.path="document-thumbnail";
                    info.source_width=result->width;info.source_height=result->height;
                    info.decoded_width=result->image.width;info.decoded_height=result->image.height;
                    work(info.admitted_work_pixels,geometry(result->width,result->height,limits.jpeg_coded_pixels,limits),limits);
                    work(info.admitted_work_pixels,geometry(result->image.width,result->image.height,limits.source_pixels,limits),limits);
                    cancel.check();
                    return {finish_thumbnail(std::move(result->image),std::min(edge,limits.output_edge),1,limits,cancel),info};
                }
            }
            if(length>inspPrefix&&length<=256ull*1024*1024&&
               starts(b,{255,216,255,225})&&starts(signature.subspan(6),{'E','x','i','f',0,0,'I','I'})){
                std::array<std::uint8_t,32> trailer{};
                Source::read(&src,length-trailer.size(),trailer);
                if(has_insta360_trailer(trailer)){
                    std::vector<std::uint8_t> prefix(inspPrefix);
                    Source::read(&src,0,prefix);
                    if(auto result=insp_preview(prefix,std::min(edge,limits.output_edge),limits,cancel))
                        return std::move(*result);
                }
            }
            if(auto result=camera_stream({length,&src,Source::read},b,std::min(edge,limits.output_edge),limits,cancel))
                return std::move(*result);
            if(((starts(b,{'I','I',42,0})&&!has_cr2_signature(b))||starts(b,{'I','I',43,0})||
                starts(b,{'M','M',0,42})||starts(b,{'M','M',0,43}))&&camera_signature(b).empty()){
                TiffInput in{length,&src,Source::read};
                const auto size=std::min(edge,limits.output_edge);
                try{return tiff_image(in,size,limits,cancel);}
                catch(const std::runtime_error&){
                    cancel.check();
                    if(!limits.large_flat_stream||length<=limits.input_bytes||
                       limits.decode_work_pixels!=ThumbnailLimits{}.decode_work_pixels||
                       limits.resize_taps!=ThumbnailLimits{}.resize_taps)throw;
                    // No extension of the compressed-codec budget. Only a
                    // verified contiguous 8-bit raster may exceed 64 MiB.
                    src.remaining=(3ull<<30)+limits.input_bytes;
                    in.contiguousOnly=true;
                    return tiff_image(in,size,limits,cancel);
                }
            }
        }catch(const std::runtime_error&){cancel.check();}
    }
    try{
        if(signature.empty()||starts(signature.subspan(4),{'f','t','y','p'})){
            if(auto result=linked_preview(stream,std::min(edge,limits.output_edge),limits,cancel))return std::move(*result);
        }
    }catch(const std::runtime_error&){cancel.check();}
    // Seekable JPEGs can fill the final snapshot directly on every host.
    // Preserve the other Quick Look paths and specialised TIFF/X3F readers.
    bool direct=starts(signature,{255,216,255});
#if defined(__APPLE__) && defined(CPV_ARM64)
    direct=direct||(!cancel.requested&&signature.size()==16&&signature[0]!='I'&&
                    signature[0]!='M'&&!starts(signature,{'F','O','V','b'}));
#endif
    if(direct&&signature.size()==16&&length<=limits.input_bytes&&stream.seek(signature.size())){
        cancel.check();
        auto storage=std::make_unique_for_overwrite<std::uint8_t[]>(std::size_t(length));
        std::span pixels(storage.get(),std::size_t(length));
        std::copy(signature.begin(),signature.end(),pixels.begin());
        auto rest=pixels.subspan(signature.size());
        bool eof=false;
        while(!rest.empty()){
            cancel.check();
            const auto count=std::min<std::size_t>(rest.size(),cancel.requested?65536u:1u<<20);
            auto read=stream.read(rest.first(count));
            if(!read.bytes||read.bytes>count||
               (read.end&&rest.size()!=read.bytes))
                throw ThumbnailError(ThumbnailFailure::stream,"Short thumbnail input");
            rest=rest.subspan(read.bytes);
            eof=read.end;
        }
        if(!eof){
            std::uint8_t extra;
            auto end=stream.read({&extra,1});
            if(end.bytes||!end.end)throw ThumbnailError(ThumbnailFailure::stream,"Thumbnail length changed");
        }
        cancel.check();
        return decode_thumbnail(pixels,edge,limits,cancel,host);
    }
    return decode_thumbnail(read_thumbnail_input(stream,limits,cancel,signature),edge,limits,cancel,host);
}
} // namespace cpv
